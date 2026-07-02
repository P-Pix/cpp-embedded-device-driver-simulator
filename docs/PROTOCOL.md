# Binary Protocol Specification

This document describes the command/response protocol used between the C++ driver and the simulated embedded device.

## Byte order

All multi-byte integer values are little-endian.

## Frame layout

```text
Offset  Size  Field
0       1     MAGIC_0 = 0xED
1       1     MAGIC_1 = 0xD5
2       1     VERSION = 0x01
3       1     KIND
4       2     SEQUENCE
6       1     COMMAND
7       1     STATUS
8       2     PAYLOAD_LENGTH
10      N     PAYLOAD
10+N    4     CRC32
```

`CRC32` is computed over all bytes from offset 0 through the last payload byte. The CRC field is excluded from the CRC calculation.

Maximum payload size is 4096 bytes.

## KIND values

| Name | Value | Meaning |
| --- | ---: | --- |
| Request | `0x01` | Host to device command |
| Response | `0x02` | Device to host response |

## STATUS values

| Name | Value | Meaning |
| --- | ---: | --- |
| OK | `0x00` | Command completed successfully |
| UNKNOWN_COMMAND | `0x01` | Command code is not supported |
| BAD_PAYLOAD | `0x02` | Payload is malformed or out of range |
| CRC_ERROR | `0x03` | Device detected a CRC error |
| BUSY | `0x04` | Device is temporarily busy; driver may retry |
| INTERNAL_ERROR | `0x05` | Simulated firmware-side failure |

Requests always set `STATUS` to `OK`. Responses set `STATUS` to the command result.

## Commands

| Command | Value | Request payload | Response payload |
| --- | ---: | --- | --- |
| PING | `0x01` | Empty | Device information |
| GET_TEMPERATURE | `0x10` | Empty | Temperature sample |
| GET_BATTERY | `0x11` | Empty | Battery status |
| GET_IMU | `0x12` | Empty | IMU sample |
| GET_GPS | `0x13` | Empty | GPS fix |
| GET_RADIO_STATUS | `0x14` | Empty | Radio status |
| SET_SAMPLE_RATE | `0x20` | `uint16 sample_rate_hz` | Empty |
| RESET | `0x30` | Empty | Empty |

## Payload schemas

### PING response

```text
uint8   firmware_major
uint8   firmware_minor
uint32  serial_number
uint8   device_name_length
bytes   device_name_ascii
```

### GET_TEMPERATURE response

```text
int16   temperature_centi_celsius
uint64  sample_counter
```

Temperature in degrees Celsius is `temperature_centi_celsius / 100.0`.

### GET_BATTERY response

```text
uint16  millivolts
uint8   percent
uint8   flags
```

Battery flags:

| Bit | Meaning |
| ---: | --- |
| 0 | Charging |
| 1 | Low battery |

### GET_IMU response

```text
int16   accel_x_milli_g
int16   accel_y_milli_g
int16   accel_z_milli_g
int16   gyro_x_centi_deg_per_sec
int16   gyro_y_centi_deg_per_sec
int16   gyro_z_centi_deg_per_sec
uint64  sample_counter
```

Acceleration conversion:

```text
m/s^2 = milli_g * 9.80665 / 1000.0
```

Gyroscope conversion:

```text
deg/s = centi_deg_per_sec / 100.0
```

### GET_GPS response

```text
uint8   has_fix
int32   latitude_e7
int32   longitude_e7
int32   altitude_mm
uint8   satellites
uint64  timestamp_unix
```

If `has_fix` is zero, the C++ API exposes latitude, longitude and altitude as empty `std::optional` values.

### GET_RADIO_STATUS response

```text
int16   rssi_dbm_x10
uint8   link_up
uint32  rx_packets
uint32  tx_packets
```

RSSI conversion:

```text
dBm = rssi_dbm_x10 / 10.0
```

## Error handling rules

The driver rejects a response when:

- the magic bytes are invalid;
- the protocol version is unsupported;
- the payload length is too large;
- the frame size does not match the payload length;
- the CRC-32 value does not match;
- the response sequence differs from the request sequence;
- the response command differs from the request command;
- the response status is not `OK` after retries.

The driver retries timeouts, CRC/protocol failures and `BUSY` responses according to `DriverConfig::retries`.
