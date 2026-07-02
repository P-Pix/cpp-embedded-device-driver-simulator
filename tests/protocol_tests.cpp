#include "test_framework.hpp"

#include "edds/crc32.hpp"
#include "edds/errors.hpp"
#include "edds/protocol.hpp"

#include <cstdint>
#include <string>

TEST_CASE("crc32 matches standard test vector") {
    const std::string input = "123456789";
    const auto value = edds::crc32(reinterpret_cast<const std::uint8_t*>(input.data()), input.size());
    EXPECT_EQ(value, 0xCBF43926U);
}

TEST_CASE("protocol codec round-trips a request frame") {
    edds::Frame frame;
    frame.kind = edds::MessageKind::Request;
    frame.sequence = 42;
    frame.command = edds::Command::GetTemperature;
    frame.status = edds::Status::Ok;
    frame.payload = {0xAA, 0xBB, 0xCC};

    const auto encoded = edds::ProtocolCodec::encode(frame);
    const auto decoded = edds::ProtocolCodec::decode(encoded);

    EXPECT_EQ(decoded.kind, edds::MessageKind::Request);
    EXPECT_EQ(decoded.sequence, 42);
    EXPECT_EQ(decoded.command, edds::Command::GetTemperature);
    EXPECT_EQ(decoded.status, edds::Status::Ok);
    EXPECT_EQ(decoded.payload.size(), static_cast<std::size_t>(3));
    EXPECT_EQ(decoded.payload[0], 0xAA);
    EXPECT_EQ(decoded.payload[1], 0xBB);
    EXPECT_EQ(decoded.payload[2], 0xCC);
}

TEST_CASE("protocol codec rejects bad crc") {
    edds::Frame frame{edds::MessageKind::Response, 7, edds::Command::Ping, edds::Status::Ok, {1, 2, 3}};
    auto encoded = edds::ProtocolCodec::encode(frame);
    encoded.back() ^= 0x55;
    EXPECT_THROW((void)edds::ProtocolCodec::decode(encoded), edds::ProtocolError);
}

TEST_CASE("protocol codec rejects bad magic") {
    edds::Frame frame{edds::MessageKind::Response, 7, edds::Command::Ping, edds::Status::Ok, {1, 2, 3}};
    auto encoded = edds::ProtocolCodec::encode(frame);
    encoded[0] = 0x00;
    EXPECT_THROW((void)edds::ProtocolCodec::decode(encoded), edds::ProtocolError);
}

TEST_CASE("binary helpers encode and decode little-endian payloads") {
    edds::Bytes payload;
    edds::binary::append_u8(payload, 0x12);
    edds::binary::append_u16_le(payload, 0x3456);
    edds::binary::append_i16_le(payload, -123);
    edds::binary::append_u32_le(payload, 0xABCDEF42U);
    edds::binary::append_string_u8(payload, "dev");

    std::size_t offset = 0;
    EXPECT_EQ(edds::binary::read_u8(payload, offset), 0x12);
    EXPECT_EQ(edds::binary::read_u16_le(payload, offset), 0x3456);
    EXPECT_EQ(edds::binary::read_i16_le(payload, offset), static_cast<std::int16_t>(-123));
    EXPECT_EQ(edds::binary::read_u32_le(payload, offset), 0xABCDEF42U);
    EXPECT_EQ(edds::binary::read_string_u8(payload, offset), std::string("dev"));
    edds::binary::require_consumed(payload, offset);
}
