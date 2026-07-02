#pragma once

#include "edds/protocol.hpp"
#include "edds/transport.hpp"
#include "edds/types.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>

namespace edds {

struct DriverConfig {
    std::chrono::milliseconds request_timeout{250};
    std::uint8_t retries{2};
};

class DeviceDriver final {
public:
    DeviceDriver(std::unique_ptr<ITransport> transport, DriverConfig config = {});
    ~DeviceDriver();

    DeviceDriver(const DeviceDriver&) = delete;
    DeviceDriver& operator=(const DeviceDriver&) = delete;
    DeviceDriver(DeviceDriver&&) noexcept = default;
    DeviceDriver& operator=(DeviceDriver&&) noexcept = default;

    void connect();
    void close() noexcept;
    [[nodiscard]] bool is_open() const noexcept;

    [[nodiscard]] DeviceInfo ping();
    [[nodiscard]] TemperatureSample read_temperature();
    [[nodiscard]] BatteryStatus read_battery();
    [[nodiscard]] ImuSample read_imu();
    [[nodiscard]] GpsFix read_gps();
    [[nodiscard]] RadioStatus read_radio_status();
    void set_sample_rate(std::uint16_t hz);
    void reset();

private:
    std::unique_ptr<ITransport> transport_;
    DriverConfig config_;
    std::uint16_t next_sequence_{1};
    mutable std::mutex mutex_;

    [[nodiscard]] Frame transact(Command command, const Bytes& payload = {});
    [[nodiscard]] Frame receive_frame();
    [[nodiscard]] std::uint16_t allocate_sequence() noexcept;
};

} // namespace edds
