# Testing

## Run all tests

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

## Test design

Tests are located in `tests/` and are registered through CTest. The project intentionally ships a small dependency-free test harness so the repository builds without fetching packages from the network.

The C++ tests use a mock transport instead of the Unix socket transport. This makes driver tests deterministic and fast.

## Covered behavior

Protocol tests:

- CRC-32 standard vector;
- encode/decode round trip;
- CRC mismatch rejection;
- magic byte rejection;
- binary payload helper coverage.

Driver tests:

- request frame generation;
- PING response decoding;
- temperature response decoding;
- battery response decoding;
- retry after read timeout;
- retry after BUSY status;
- non-OK device status propagation through `DeviceError`;
- mismatched sequence rejection.

## GoogleTest migration note

GoogleTest would also fit this project well. The current test harness uses macros that intentionally resemble common unit-test style:

- `TEST_CASE`;
- `EXPECT_EQ`;
- `EXPECT_TRUE`;
- `EXPECT_FALSE`;
- `EXPECT_NEAR`;
- `EXPECT_THROW`.

To migrate to GoogleTest later, replace `tests/test_framework.hpp` with GoogleTest includes and map each `TEST_CASE` body to a `TEST(SuiteName, TestName)` block. The mock transport can be kept as-is or replaced by GoogleMock expectations.
