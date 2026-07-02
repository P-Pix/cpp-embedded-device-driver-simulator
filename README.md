# cpp-embedded-device-driver-simulator

A C++20 Linux driver-style abstraction communicating with a simulated embedded device over a binary command protocol, with timeout handling, mocks and automated tests.

The project models a small embedded hardware unit exposing multiple sensors through a low-level protocol:

- temperature sensor;
- battery monitor;
- inertial measurement unit;
- GPS receiver;
- radio status monitor.

No physical hardware is required. A Python simulator exposes a Unix domain socket and behaves like a device firmware endpoint. The C++ side implements the driver, transport abstraction, binary frame codec, CRC validation, retry logic, logging and a command-line client.

## Features

- C++20 driver library with a clean, testable API.
- Linux Unix domain socket transport with RAII resource management.
- Binary request/response protocol with fixed header, payload length and CRC-32.
- Timeout handling for reads and writes.
- Retry handling for timeouts, corrupted responses and device BUSY status.
- Controlled exception hierarchy for transport, protocol and device errors.
- Mockable `ITransport` interface for unit tests.
- Python device simulator with artificial delay, dropped responses, busy responses and corrupted responses.
- CTest-based automated tests with a dependency-free test harness.
- English technical documentation.

## Repository layout

```text
.
├── apps/                       # C++ command-line client
├── docs/                       # Technical documentation
├── include/edds/               # Public C++ driver headers
├── simulator/                  # Python simulated embedded device
├── src/                        # Driver implementation
├── tests/                      # Unit tests and mock transport
├── tools/                      # Demo and protocol helper tools
├── CMakeLists.txt
├── README.md
└── VERIFICATION.md
```

## Build

Requirements:

- Linux;
- CMake 3.16 or newer;
- a C++20 compiler such as GCC or Clang;
- Python 3.9 or newer for the simulator.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
```

## Run the simulator

Start the simulated device in a first terminal:

```bash
./simulator/device_simulator.py --socket /tmp/edds_device.sock --verbose
```

Example simulator options:

```bash
./simulator/device_simulator.py \
  --socket /tmp/edds_device.sock \
  --delay-ms 20 \
  --drop-rate 0.05 \
  --error-rate 0.02 \
  --busy-rate 0.05 \
  --verbose
```

## Run the C++ driver CLI

In another terminal:

```bash
./build/edds_cli --socket /tmp/edds_device.sock --command all
```

Useful commands:

```bash
./build/edds_cli --socket /tmp/edds_device.sock --command ping
./build/edds_cli --socket /tmp/edds_device.sock --command temperature
./build/edds_cli --socket /tmp/edds_device.sock --command battery
./build/edds_cli --socket /tmp/edds_device.sock --command imu
./build/edds_cli --socket /tmp/edds_device.sock --command gps
./build/edds_cli --socket /tmp/edds_device.sock --command radio
./build/edds_cli --socket /tmp/edds_device.sock --command sample-rate --sample-rate 50
./build/edds_cli --socket /tmp/edds_device.sock --command reset
```

Run several polling cycles:

```bash
./build/edds_cli --socket /tmp/edds_device.sock --command all --poll 5 --sleep-ms 250
```

Enable debug logs:

```bash
./build/edds_cli --socket /tmp/edds_device.sock --command all --debug --log-file edds.log
```

## Run tests

```bash
ctest --test-dir build --output-on-failure
```

The unit tests cover:

- CRC-32 known vector;
- protocol encode/decode round trip;
- bad CRC detection;
- bad magic detection;
- binary payload helpers;
- driver API decoding;
- mock transport request validation;
- retry after timeout;
- retry after BUSY status;
- device error propagation;
- mismatched sequence rejection.

## Quick demo

```bash
./tools/run_demo.sh
```

The script starts the Python simulator, runs the C++ CLI against it, and stops the simulator automatically.

## C++ API example

```cpp
#include "edds/device_driver.hpp"
#include "edds/unix_socket_transport.hpp"

#include <iostream>
#include <memory>

int main() {
    auto transport = std::make_unique<edds::UnixSocketTransport>("/tmp/edds_device.sock");

    edds::DriverConfig config;
    config.request_timeout = std::chrono::milliseconds(250);
    config.retries = 2;

    edds::DeviceDriver driver(std::move(transport), config);
    driver.connect();

    const auto info = driver.ping();
    const auto temperature = driver.read_temperature();

    std::cout << info.device_name << " temperature="
              << temperature.celsius << " C\n";
}
```

## Protocol summary

Each frame is encoded as:

```text
MAGIC | VERSION | KIND | SEQUENCE | COMMAND | STATUS | PAYLOAD_LENGTH | PAYLOAD | CRC32
```

All integer fields are little-endian. CRC-32 is computed over the header and payload, excluding the CRC field itself. See [`docs/PROTOCOL.md`](docs/PROTOCOL.md) for the full frame layout and payload schemas.

## Design goals

This project is intentionally close to a real Linux embedded driver integration layer without requiring real hardware. It demonstrates:

- hardware abstraction;
- binary protocol design;
- deterministic error handling;
- socket-based Linux I/O;
- RAII and smart pointer ownership;
- `std::optional` for nullable GPS fix data;
- `std::variant` for generic sensor readings;
- unit testing with mocks;
- automated testing through CMake and CTest.

## License

MIT.
