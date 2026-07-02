# Technical Design

## Goal

The goal is to model a realistic embedded-device integration project without real hardware. The Python simulator behaves like a firmware endpoint. The C++ side behaves like a Linux driver-facing software layer that hides binary protocol details behind a clean API.

## Architecture

```text
+------------------+        Unix domain socket        +-------------------------+
| C++ application  | <------------------------------> | Python device simulator |
+------------------+                                  +-------------------------+
          |
          v
+------------------+
| DeviceDriver     |
+------------------+
          |
          v
+------------------+       +------------------+       +------------------+
| ProtocolCodec    |       | ITransport       |       | Logger           |
| CRC-32           |       | UnixSocketTransport       | thread-safe logs |
+------------------+       +------------------+       +------------------+
```

## C++ modules

### `DeviceDriver`

`DeviceDriver` is the main public API. It owns a transport through `std::unique_ptr<ITransport>` and exposes typed methods:

- `ping()`;
- `read_temperature()`;
- `read_battery()`;
- `read_imu()`;
- `read_gps()`;
- `read_radio_status()`;
- `set_sample_rate()`;
- `reset()`.

The class is non-copyable because it owns an I/O resource. Its public operations are protected by a mutex so a shared driver instance serializes concurrent requests safely.

### `ITransport`

`ITransport` is a minimal interface used by the driver:

```cpp
class ITransport {
public:
    virtual void connect() = 0;
    virtual void close() noexcept = 0;
    virtual void write_exact(const Bytes&, std::chrono::milliseconds timeout) = 0;
    virtual Bytes read_exact(std::size_t size, std::chrono::milliseconds timeout) = 0;
    virtual bool is_open() const noexcept = 0;
};
```

This abstraction makes the driver testable without sockets. Tests inject `MockTransport` to simulate valid frames, timeouts, BUSY responses and protocol errors.

### `UnixSocketTransport`

The Linux transport uses `AF_UNIX` and `SOCK_STREAM`. It uses RAII to close the file descriptor in the destructor. Read and write operations use `poll()` to implement timeouts.

### `ProtocolCodec`

`ProtocolCodec` encodes and decodes binary frames. It validates:

- magic bytes;
- protocol version;
- message kind;
- command ID;
- status ID;
- payload length;
- CRC-32.

### Exceptions

The project uses controlled exceptions instead of returning unstructured error codes:

- `TimeoutError` for read/write timeouts;
- `TransportError` for socket-level errors;
- `ProtocolError` for malformed frames;
- `DeviceError` for non-OK device status;
- `DriverError` as the common base class.

## Retry strategy

A transaction is retried when:

- a timeout occurs;
- a malformed or corrupted frame is received;
- the simulated device returns `BUSY`.

A transaction is not retried forever. The limit is configured by `DriverConfig::retries`.

The same sequence number is reused across retries for a transaction. This makes delayed responses easier to associate with the original request.

## Data modelling

The public data types are strongly typed C++ structs:

- `DeviceInfo`;
- `TemperatureSample`;
- `BatteryStatus`;
- `ImuSample`;
- `GpsFix`;
- `RadioStatus`.

`GpsFix` uses `std::optional` for coordinates that are unavailable when the device has no fix. The CLI uses `std::variant` through the `Reading` alias to format heterogeneous sensor readings.

## Simulator

The Python simulator owns mutable device state:

- firmware information;
- sample counter;
- sample rate;
- battery level;
- packet counters.

Each client connection is handled by a Python thread. This lets multiple CLI invocations connect independently while sharing the same simulated device state.

The simulator can inject faults to test robustness:

- artificial latency with `--delay-ms`;
- dropped responses with `--drop-rate`;
- corrupted responses with `--error-rate`;
- BUSY responses with `--busy-rate`.

## Testing strategy

The tests are registered with CTest. A small local test harness keeps the project buildable offline and dependency-free. The structure maps directly to GoogleTest-style tests if you want to migrate later.

Important test areas:

- pure protocol tests;
- driver API tests with mock transport;
- timeout retry test;
- BUSY retry test;
- error propagation test;
- sequence mismatch test.
