#include "test_framework.hpp"

#include "mock_transport.hpp"

#include "edds/device_driver.hpp"
#include "edds/errors.hpp"
#include "edds/protocol.hpp"

#include <chrono>
#include <memory>
#include <string>

namespace {

edds::Bytes make_ping_payload() {
    edds::Bytes payload;
    edds::binary::append_u8(payload, 2);
    edds::binary::append_u8(payload, 1);
    edds::binary::append_u32_le(payload, 0x12345678U);
    edds::binary::append_string_u8(payload, "MockDevice");
    return payload;
}

edds::Bytes make_temperature_payload(std::int16_t centi_c, std::uint64_t counter) {
    edds::Bytes payload;
    edds::binary::append_i16_le(payload, centi_c);
    edds::binary::append_u64_le(payload, counter);
    return payload;
}

edds::Bytes make_battery_payload(std::uint16_t millivolts, std::uint8_t percent, std::uint8_t flags) {
    edds::Bytes payload;
    edds::binary::append_u16_le(payload, millivolts);
    edds::binary::append_u8(payload, percent);
    edds::binary::append_u8(payload, flags);
    return payload;
}

edds::Frame response(std::uint16_t sequence, edds::Command command, edds::Status status, edds::Bytes payload = {}) {
    return edds::Frame{edds::MessageKind::Response, sequence, command, status, std::move(payload)};
}

} // namespace

TEST_CASE("driver ping decodes device information and sends a request frame") {
    auto transport = std::make_unique<MockTransport>();
    auto* raw = transport.get();
    raw->push_frame(response(1, edds::Command::Ping, edds::Status::Ok, make_ping_payload()));

    edds::DeviceDriver driver(std::move(transport));
    const auto info = driver.ping();

    EXPECT_EQ(info.device_name, std::string("MockDevice"));
    EXPECT_EQ(info.firmware_major, 2);
    EXPECT_EQ(info.firmware_minor, 1);
    EXPECT_EQ(info.serial_number, 0x12345678U);
    EXPECT_EQ(raw->connect_count, 1);
    EXPECT_EQ(raw->writes.size(), static_cast<std::size_t>(1));

    const auto request = edds::ProtocolCodec::decode(raw->writes.at(0));
    EXPECT_EQ(request.kind, edds::MessageKind::Request);
    EXPECT_EQ(request.command, edds::Command::Ping);
    EXPECT_EQ(request.sequence, 1);
    EXPECT_EQ(request.payload.size(), static_cast<std::size_t>(0));
}

TEST_CASE("driver decodes temperature and battery payloads") {
    auto transport = std::make_unique<MockTransport>();
    auto* raw = transport.get();
    raw->push_frame(response(1, edds::Command::GetTemperature, edds::Status::Ok, make_temperature_payload(2534, 99)));
    raw->push_frame(response(2, edds::Command::GetBattery, edds::Status::Ok, make_battery_payload(3987, 76, 0x01)));

    edds::DeviceDriver driver(std::move(transport));
    const auto temperature = driver.read_temperature();
    const auto battery = driver.read_battery();

    EXPECT_NEAR(temperature.celsius, 25.34, 0.001);
    EXPECT_EQ(temperature.sample_counter, 99U);
    EXPECT_NEAR(battery.voltage_v, 3.987, 0.001);
    EXPECT_EQ(battery.percent, 76);
    EXPECT_TRUE(battery.charging);
    EXPECT_FALSE(battery.low);
    EXPECT_EQ(raw->writes.size(), static_cast<std::size_t>(2));
}

TEST_CASE("driver retries a read timeout") {
    auto transport = std::make_unique<MockTransport>();
    auto* raw = transport.get();
    raw->push_timeout();
    raw->push_frame(response(1, edds::Command::GetTemperature, edds::Status::Ok, make_temperature_payload(2100, 5)));

    edds::DriverConfig config;
    config.request_timeout = std::chrono::milliseconds(1);
    config.retries = 1;
    edds::DeviceDriver driver(std::move(transport), config);
    const auto temperature = driver.read_temperature();

    EXPECT_NEAR(temperature.celsius, 21.0, 0.001);
    EXPECT_EQ(raw->writes.size(), static_cast<std::size_t>(2));
}

TEST_CASE("driver retries busy status") {
    auto transport = std::make_unique<MockTransport>();
    auto* raw = transport.get();
    raw->push_frame(response(1, edds::Command::GetTemperature, edds::Status::Busy));
    raw->push_frame(response(1, edds::Command::GetTemperature, edds::Status::Ok, make_temperature_payload(1995, 6)));

    edds::DriverConfig config;
    config.retries = 1;
    edds::DeviceDriver driver(std::move(transport), config);
    const auto temperature = driver.read_temperature();

    EXPECT_NEAR(temperature.celsius, 19.95, 0.001);
    EXPECT_EQ(raw->writes.size(), static_cast<std::size_t>(2));
}

TEST_CASE("driver throws DeviceError for non-OK status") {
    auto transport = std::make_unique<MockTransport>();
    transport->push_frame(response(1, edds::Command::SetSampleRate, edds::Status::BadPayload));

    edds::DeviceDriver driver(std::move(transport));
    EXPECT_THROW(driver.set_sample_rate(0), edds::DeviceError);
}

TEST_CASE("driver rejects mismatched sequence") {
    auto transport = std::make_unique<MockTransport>();
    transport->push_frame(response(77, edds::Command::Ping, edds::Status::Ok, make_ping_payload()));

    edds::DriverConfig config;
    config.retries = 0;
    edds::DeviceDriver driver(std::move(transport), config);
    EXPECT_THROW((void)driver.ping(), edds::ProtocolError);
}
