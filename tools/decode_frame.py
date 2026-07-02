#!/usr/bin/env python3
"""Decode a hexadecimal EDDS protocol frame.

Example:
    ./tools/decode_frame.py edd5010201000100000000000000
"""

from __future__ import annotations

import argparse
import struct
import zlib

MAGIC = b"\xED\xD5"
HEADER_SIZE = 10
CRC_SIZE = 4


def main() -> int:
    parser = argparse.ArgumentParser(description="Decode an EDDS binary protocol frame from hex")
    parser.add_argument("hex", help="Frame bytes encoded as hexadecimal")
    args = parser.parse_args()

    data = bytes.fromhex(args.hex.replace(" ", ""))
    if len(data) < HEADER_SIZE + CRC_SIZE:
        raise SystemExit("frame too short")

    magic, version, kind, sequence, command, status, payload_len = struct.unpack("<2sBBHBBH", data[:HEADER_SIZE])
    if magic != MAGIC:
        raise SystemExit(f"bad magic: {magic.hex()}")
    expected_len = HEADER_SIZE + payload_len + CRC_SIZE
    if len(data) != expected_len:
        raise SystemExit(f"bad size: got {len(data)}, expected {expected_len}")

    payload = data[HEADER_SIZE : HEADER_SIZE + payload_len]
    expected_crc = struct.unpack("<I", data[HEADER_SIZE + payload_len :])[0]
    actual_crc = zlib.crc32(data[: HEADER_SIZE + payload_len]) & 0xFFFFFFFF

    print(f"version={version}")
    print(f"kind=0x{kind:02X}")
    print(f"sequence={sequence}")
    print(f"command=0x{command:02X}")
    print(f"status=0x{status:02X}")
    print(f"payload_len={payload_len}")
    print(f"payload_hex={payload.hex()}")
    print(f"crc_expected=0x{expected_crc:08X}")
    print(f"crc_actual=0x{actual_crc:08X}")
    print(f"crc_ok={expected_crc == actual_crc}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
