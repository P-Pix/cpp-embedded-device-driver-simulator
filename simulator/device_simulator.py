#!/usr/bin/env python3
"""Simulated embedded device for the C++ driver project.

The simulator exposes a Unix domain socket and speaks the same binary
command/response protocol as the C++ driver. It models a composite device:
temperature sensor, battery monitor, IMU, GPS and radio link status.
"""

from __future__ import annotations

import argparse
import math
import os
import random
import socket
import struct
import threading
import time
import zlib
from dataclasses import dataclass
from typing import Optional

MAGIC = b"\xED\xD5"
VERSION = 1
KIND_REQUEST = 0x01
KIND_RESPONSE = 0x02
STATUS_OK = 0x00
STATUS_UNKNOWN_COMMAND = 0x01
STATUS_BAD_PAYLOAD = 0x02
STATUS_CRC_ERROR = 0x03
STATUS_BUSY = 0x04
STATUS_INTERNAL_ERROR = 0x05
HEADER_SIZE = 10
CRC_SIZE = 4
MAX_PAYLOAD = 4096

CMD_PING = 0x01
CMD_GET_TEMPERATURE = 0x10
CMD_GET_BATTERY = 0x11
CMD_GET_IMU = 0x12
CMD_GET_GPS = 0x13
CMD_GET_RADIO_STATUS = 0x14
CMD_SET_SAMPLE_RATE = 0x20
CMD_RESET = 0x30


def command_name(command: int) -> str:
    return {
        CMD_PING: "PING",
        CMD_GET_TEMPERATURE: "GET_TEMPERATURE",
        CMD_GET_BATTERY: "GET_BATTERY",
        CMD_GET_IMU: "GET_IMU",
        CMD_GET_GPS: "GET_GPS",
        CMD_GET_RADIO_STATUS: "GET_RADIO_STATUS",
        CMD_SET_SAMPLE_RATE: "SET_SAMPLE_RATE",
        CMD_RESET: "RESET",
    }.get(command, f"UNKNOWN_0x{command:02X}")


class ProtocolError(RuntimeError):
    pass


@dataclass
class Frame:
    kind: int
    sequence: int
    command: int
    status: int
    payload: bytes


def encode_frame(frame: Frame) -> bytes:
    if len(frame.payload) > MAX_PAYLOAD:
        raise ProtocolError("payload too large")
    header = struct.pack(
        "<2sBBHBBH",
        MAGIC,
        VERSION,
        frame.kind,
        frame.sequence,
        frame.command,
        frame.status,
        len(frame.payload),
    )
    crc = zlib.crc32(header + frame.payload) & 0xFFFFFFFF
    return header + frame.payload + struct.pack("<I", crc)


def decode_frame(raw: bytes) -> Frame:
    if len(raw) < HEADER_SIZE + CRC_SIZE:
        raise ProtocolError("frame too short")
    magic, version, kind, sequence, command, status, payload_len = struct.unpack(
        "<2sBBHBBH", raw[:HEADER_SIZE]
    )
    if magic != MAGIC:
        raise ProtocolError("invalid magic")
    if version != VERSION:
        raise ProtocolError("unsupported version")
    if payload_len > MAX_PAYLOAD:
        raise ProtocolError("payload too large")
    expected = HEADER_SIZE + payload_len + CRC_SIZE
    if len(raw) != expected:
        raise ProtocolError("frame length mismatch")
    expected_crc = struct.unpack("<I", raw[HEADER_SIZE + payload_len : expected])[0]
    actual_crc = zlib.crc32(raw[: HEADER_SIZE + payload_len]) & 0xFFFFFFFF
    if expected_crc != actual_crc:
        raise ProtocolError("crc mismatch")
    payload = raw[HEADER_SIZE : HEADER_SIZE + payload_len]
    return Frame(kind=kind, sequence=sequence, command=command, status=status, payload=payload)


def read_exact(sock: socket.socket, size: int) -> Optional[bytes]:
    chunks = bytearray()
    while len(chunks) < size:
        chunk = sock.recv(size - len(chunks))
        if not chunk:
            return None
        chunks.extend(chunk)
    return bytes(chunks)


@dataclass
class DeviceState:
    firmware_major: int = 1
    firmware_minor: int = 4
    serial_number: int = 0xEDD50042
    sample_counter: int = 0
    sample_rate_hz: int = 10
    battery_mv: int = 4150
    battery_percent: int = 93
    rx_packets: int = 0
    tx_packets: int = 0

    def reset(self) -> None:
        self.sample_counter = 0
        self.sample_rate_hz = 10
        self.battery_mv = 4150
        self.battery_percent = 93
        self.rx_packets = 0
        self.tx_packets = 0


class SimulatedDevice:
    def __init__(self) -> None:
        self.state = DeviceState()
        self.lock = threading.Lock()

    def handle(self, request: Frame) -> Frame:
        if request.kind != KIND_REQUEST:
            return self.response(request, STATUS_BAD_PAYLOAD, b"")

        with self.lock:
            self.state.sample_counter += 1
            self.state.rx_packets += 1

            try:
                payload = self._handle_payload(request.command, request.payload)
                status = STATUS_OK
            except ValueError:
                payload = b""
                status = STATUS_BAD_PAYLOAD
            except KeyError:
                payload = b""
                status = STATUS_UNKNOWN_COMMAND
            except Exception:
                payload = b""
                status = STATUS_INTERNAL_ERROR

            self.state.tx_packets += 1
            return self.response(request, status, payload)

    @staticmethod
    def response(request: Frame, status: int, payload: bytes) -> Frame:
        return Frame(
            kind=KIND_RESPONSE,
            sequence=request.sequence,
            command=request.command,
            status=status,
            payload=payload,
        )

    def _handle_payload(self, command: int, payload: bytes) -> bytes:
        if command == CMD_PING:
            if payload:
                raise ValueError("PING expects an empty payload")
            name = b"EDDS-SIM-IMU-GPS-RADIO"
            return struct.pack("<BBIB", self.state.firmware_major, self.state.firmware_minor, self.state.serial_number, len(name)) + name

        if command == CMD_GET_TEMPERATURE:
            if payload:
                raise ValueError("temperature command expects an empty payload")
            value_c = 23.5 + 2.5 * math.sin(self.state.sample_counter / 8.0)
            temp_centi = int(round(value_c * 100.0))
            return struct.pack("<hq", temp_centi, self.state.sample_counter)

        if command == CMD_GET_BATTERY:
            if payload:
                raise ValueError("battery command expects an empty payload")
            self.state.battery_mv = max(3300, self.state.battery_mv - (1 if self.state.sample_counter % 25 == 0 else 0))
            self.state.battery_percent = max(5, int((self.state.battery_mv - 3300) * 100 / 900))
            flags = 0x00
            if self.state.battery_percent < 20:
                flags |= 0x02
            return struct.pack("<HBB", self.state.battery_mv, self.state.battery_percent, flags)

        if command == CMD_GET_IMU:
            if payload:
                raise ValueError("IMU command expects an empty payload")
            t = self.state.sample_counter / 12.0
            accel_mg = [int(20 * math.sin(t)), int(15 * math.cos(t)), int(1000 + 5 * math.sin(t / 2.0))]
            gyro_cdps = [int(10 * math.sin(t)), int(20 * math.cos(t)), int(5 * math.sin(t / 3.0))]
            return struct.pack("<hhhhhhQ", *(accel_mg + gyro_cdps), self.state.sample_counter)

        if command == CMD_GET_GPS:
            if payload:
                raise ValueError("GPS command expects an empty payload")
            has_fix = 1
            lat_e7 = int(round(48.8566 * 10_000_000))
            lon_e7 = int(round(2.3522 * 10_000_000))
            alt_mm = 35000
            satellites = 9 + (self.state.sample_counter % 4)
            return struct.pack("<BiiiBQ", has_fix, lat_e7, lon_e7, alt_mm, satellites, int(time.time()))

        if command == CMD_GET_RADIO_STATUS:
            if payload:
                raise ValueError("radio status command expects an empty payload")
            rssi_x10 = -725 + int(20 * math.sin(self.state.sample_counter / 10.0))
            link_up = 1
            return struct.pack("<hBII", rssi_x10, link_up, self.state.rx_packets, self.state.tx_packets)

        if command == CMD_SET_SAMPLE_RATE:
            if len(payload) != 2:
                raise ValueError("SET_SAMPLE_RATE expects uint16 Hz")
            sample_rate = struct.unpack("<H", payload)[0]
            if sample_rate == 0 or sample_rate > 1000:
                raise ValueError("invalid sample rate")
            self.state.sample_rate_hz = sample_rate
            return b""

        if command == CMD_RESET:
            if payload:
                raise ValueError("RESET expects an empty payload")
            self.state.reset()
            return b""

        raise KeyError(command)


def corrupt_random_byte(data: bytes) -> bytes:
    if not data:
        return data
    arr = bytearray(data)
    index = random.randrange(len(arr))
    arr[index] ^= 0x55
    return bytes(arr)


def handle_client(conn: socket.socket, address: str, device: SimulatedDevice, args: argparse.Namespace) -> None:
    with conn:
        while True:
            try:
                header = read_exact(conn, HEADER_SIZE)
                if header is None:
                    return
                payload_len = struct.unpack("<H", header[8:10])[0]
                body = read_exact(conn, payload_len + CRC_SIZE)
                if body is None:
                    return
                request = decode_frame(header + body)

                if args.verbose:
                    print(f"RX seq={request.sequence} cmd={command_name(request.command)} len={len(request.payload)}", flush=True)

                if args.delay_ms > 0:
                    time.sleep(args.delay_ms / 1000.0)

                if random.random() < args.drop_rate:
                    if args.verbose:
                        print("DROP response to simulate timeout", flush=True)
                    continue

                if random.random() < args.busy_rate:
                    response = SimulatedDevice.response(request, STATUS_BUSY, b"")
                else:
                    response = device.handle(request)

                response_bytes = encode_frame(response)
                if random.random() < args.error_rate:
                    response_bytes = corrupt_random_byte(response_bytes)
                    if args.verbose:
                        print("CORRUPT response to simulate communication error", flush=True)

                conn.sendall(response_bytes)
            except ProtocolError as exc:
                print(f"protocol error from client: {exc}", flush=True)
                return
            except OSError as exc:
                print(f"client I/O error: {exc}", flush=True)
                return


def run_server(args: argparse.Namespace) -> None:
    random.seed(args.seed)
    try:
        os.unlink(args.socket)
    except FileNotFoundError:
        pass

    device = SimulatedDevice()
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        server.bind(args.socket)
        os.chmod(args.socket, 0o666)
        server.listen(args.backlog)
        print(f"Embedded device simulator listening on {args.socket}", flush=True)
        print("Press Ctrl+C to stop.", flush=True)

        while True:
            conn, _ = server.accept()
            thread = threading.Thread(
                target=handle_client,
                args=(conn, args.socket, device, args),
                daemon=True,
            )
            thread.start()
    finally:
        server.close()
        try:
            os.unlink(args.socket)
        except FileNotFoundError:
            pass


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Unix socket simulator for the EDDS C++ driver")
    parser.add_argument("--socket", default="/tmp/edds_device.sock", help="Unix socket path")
    parser.add_argument("--delay-ms", type=int, default=0, help="Artificial response latency")
    parser.add_argument("--drop-rate", type=float, default=0.0, help="Probability of dropping a response")
    parser.add_argument("--error-rate", type=float, default=0.0, help="Probability of corrupting a response")
    parser.add_argument("--busy-rate", type=float, default=0.0, help="Probability of returning STATUS_BUSY")
    parser.add_argument("--seed", type=int, default=7, help="Random seed")
    parser.add_argument("--backlog", type=int, default=8, help="Listen backlog")
    parser.add_argument("--verbose", action="store_true", help="Print every received command")
    args = parser.parse_args()
    for name in ("drop_rate", "error_rate", "busy_rate"):
        value = getattr(args, name)
        if value < 0.0 or value > 1.0:
            raise SystemExit(f"{name} must be between 0 and 1")
    if args.delay_ms < 0:
        raise SystemExit("delay_ms must be non-negative")
    return args


if __name__ == "__main__":
    run_server(parse_args())
