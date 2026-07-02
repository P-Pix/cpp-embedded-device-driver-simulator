# Device Simulator

The simulator is implemented in `simulator/device_simulator.py`. It exposes a Unix domain socket and speaks the binary protocol documented in `docs/PROTOCOL.md`.

## Start

```bash
./simulator/device_simulator.py --socket /tmp/edds_device.sock --verbose
```

## Options

| Option | Description |
| --- | --- |
| `--socket PATH` | Unix domain socket path |
| `--delay-ms N` | Adds artificial response latency |
| `--drop-rate P` | Probability between 0 and 1 of dropping a response |
| `--error-rate P` | Probability between 0 and 1 of corrupting a response |
| `--busy-rate P` | Probability between 0 and 1 of returning BUSY |
| `--seed N` | Random seed for deterministic fault injection |
| `--backlog N` | Socket listen backlog |
| `--verbose` | Print received commands |

## Examples

Normal simulator:

```bash
./simulator/device_simulator.py --socket /tmp/edds_device.sock --verbose
```

Simulator with latency and occasional faults:

```bash
./simulator/device_simulator.py \
  --socket /tmp/edds_device.sock \
  --delay-ms 25 \
  --drop-rate 0.05 \
  --error-rate 0.02 \
  --busy-rate 0.10 \
  --seed 42 \
  --verbose
```

## Simulated sensors

### Temperature

A sine wave around room temperature is returned as centi-degrees Celsius.

### Battery

Battery voltage decreases slowly from a full charge. Percentage and low-battery flags are derived from voltage.

### IMU

The simulator returns acceleration in milli-g and gyroscope values in centi-degrees per second.

### GPS

The simulator returns a fixed GPS position with a valid fix and a changing timestamp.

### Radio

RSSI varies slightly over time. RX and TX packet counters increase as commands are handled.
