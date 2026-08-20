/**
 * @file protocol.cpp
 * @brief Implémente l’encodage, le décodage et les validations du protocole EDDS.
 *
 * Le décodage refuse les trames incohérentes avant que leurs champs ou payloads ne soient interprétés par le driver.
 */

#include "edds/protocol.hpp"

#include "edds/crc32.hpp"
#include "edds/errors.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <sstream>

namespace edds {
namespace {

[[nodiscard]] std::uint16_t le16_at(const Bytes& bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes.at(offset)) |
           static_cast<std::uint16_t>(bytes.at(offset + 1) << 8U);
}

[[nodiscard]] std::uint32_t le32_at(const Bytes& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes.at(offset)) |
           (static_cast<std::uint32_t>(bytes.at(offset + 1)) << 8U) |
           (static_cast<std::uint32_t>(bytes.at(offset + 2)) << 16U) |
           (static_cast<std::uint32_t>(bytes.at(offset + 3)) << 24U);
}

[[nodiscard]] bool is_known_command(std::uint8_t value) {
    switch (static_cast<Command>(value)) {
    case Command::Ping:
    case Command::GetTemperature:
    case Command::GetBattery:
    case Command::GetImu:
    case Command::GetGps:
    case Command::GetRadioStatus:
    case Command::SetSampleRate:
    case Command::Reset:
        return true;
    }
    return false;
}

[[nodiscard]] bool is_known_status(std::uint8_t value) {
    switch (static_cast<Status>(value)) {
    case Status::Ok:
    case Status::UnknownCommand:
    case Status::BadPayload:
    case Status::CrcError:
    case Status::Busy:
    case Status::InternalError:
        return true;
    }
    return false;
}

[[nodiscard]] bool is_known_kind(std::uint8_t value) {
    return value == static_cast<std::uint8_t>(MessageKind::Request) ||
           value == static_cast<std::uint8_t>(MessageKind::Response);
}

void ensure_available(const Bytes& in, std::size_t offset, std::size_t count) {
    if (offset > in.size() || count > in.size() - offset) {
        throw ProtocolError("payload is shorter than expected");
    }
}

} // namespace

std::string to_string(MessageKind kind) {
    switch (kind) {
    case MessageKind::Request:
        return "request";
    case MessageKind::Response:
        return "response";
    }
    return "unknown-kind";
}

std::string to_string(Command command) {
    switch (command) {
    case Command::Ping:
        return "PING";
    case Command::GetTemperature:
        return "GET_TEMPERATURE";
    case Command::GetBattery:
        return "GET_BATTERY";
    case Command::GetImu:
        return "GET_IMU";
    case Command::GetGps:
        return "GET_GPS";
    case Command::GetRadioStatus:
        return "GET_RADIO_STATUS";
    case Command::SetSampleRate:
        return "SET_SAMPLE_RATE";
    case Command::Reset:
        return "RESET";
    }
    return "UNKNOWN_COMMAND";
}

std::string to_string(Status status) {
    switch (status) {
    case Status::Ok:
        return "OK";
    case Status::UnknownCommand:
        return "UNKNOWN_COMMAND";
    case Status::BadPayload:
        return "BAD_PAYLOAD";
    case Status::CrcError:
        return "CRC_ERROR";
    case Status::Busy:
        return "BUSY";
    case Status::InternalError:
        return "INTERNAL_ERROR";
    }
    return "UNKNOWN_STATUS";
}

Bytes ProtocolCodec::encode(const Frame& frame) {
    if (frame.payload.size() > MaxPayloadSize) {
        throw ProtocolError("payload exceeds maximum protocol size");
    }

    Bytes out(HeaderSize);
    out[0] = Magic0;
    out[1] = Magic1;
    out[2] = Version;
    out[3] = static_cast<std::uint8_t>(frame.kind);
    out[4] = static_cast<std::uint8_t>(frame.sequence & 0xFFU);
    out[5] = static_cast<std::uint8_t>((frame.sequence >> 8U) & 0xFFU);
    out[6] = static_cast<std::uint8_t>(frame.command);
    out[7] = static_cast<std::uint8_t>(frame.status);
    const auto payload_size = static_cast<std::uint16_t>(frame.payload.size());
    out[8] = static_cast<std::uint8_t>(payload_size & 0xFFU);
    out[9] = static_cast<std::uint8_t>((payload_size >> 8U) & 0xFFU);
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());

    const auto frame_crc = crc32(out);
    binary::append_u32_le(out, frame_crc);
    return out;
}

Frame ProtocolCodec::decode(const Bytes& bytes) {
    if (bytes.size() < HeaderSize + CrcSize) {
        throw ProtocolError("frame too short");
    }

    Bytes header(bytes.begin(), bytes.begin() + HeaderSize);
    const auto payload_length = payload_length_from_header(header);
    const auto expected_size = HeaderSize + payload_length + CrcSize;
    if (bytes.size() != expected_size) {
        throw ProtocolError("frame size does not match payload length");
    }

    Bytes body(bytes.begin() + HeaderSize, bytes.end());
    return decode_from_parts(header, body);
}

std::uint16_t ProtocolCodec::payload_length_from_header(const Bytes& header) {
    if (header.size() != HeaderSize) {
        throw ProtocolError("invalid header size");
    }
    if (header[0] != Magic0 || header[1] != Magic1) {
        throw ProtocolError("invalid frame magic");
    }
    if (header[2] != Version) {
        throw ProtocolError("unsupported protocol version");
    }
    if (!is_known_kind(header[3])) {
        throw ProtocolError("unknown message kind");
    }
    if (!is_known_command(header[6])) {
        throw ProtocolError("unknown command code");
    }
    if (!is_known_status(header[7])) {
        throw ProtocolError("unknown status code");
    }

    const auto payload_length = le16_at(header, 8);
    if (payload_length > MaxPayloadSize) {
        throw ProtocolError("payload length exceeds maximum protocol size");
    }
    return payload_length;
}

/**
 * @brief Valide les champs structurels et le CRC puis construit la Frame logique.
 *
 * Le code traite les octets reçus comme non fiables : la taille, les identifiants d’énumération
 * et l’intégrité sont contrôlés avant que le payload soit exposé à la couche driver.
 * @param header Entête de taille fixe déjà reçu.
 * @param payload_and_crc Payload suivi de son CRC wire.
 * @return Trame logique validée.
 * @throws ProtocolError Si un invariant du protocole n’est pas respecté.
 */

Frame ProtocolCodec::decode_from_parts(const Bytes& header, const Bytes& payload_and_crc) {
    const auto payload_length = payload_length_from_header(header);
    if (payload_and_crc.size() != payload_length + CrcSize) {
        throw ProtocolError("body size does not match header length");
    }

    Bytes crc_input;
    crc_input.reserve(header.size() + payload_length);
    crc_input.insert(crc_input.end(), header.begin(), header.end());
    crc_input.insert(crc_input.end(), payload_and_crc.begin(), payload_and_crc.begin() + payload_length);

    const auto expected_crc = le32_at(payload_and_crc, payload_length);
    const auto actual_crc = crc32(crc_input);
    if (expected_crc != actual_crc) {
        std::ostringstream oss;
        oss << "crc mismatch: expected 0x" << std::hex << expected_crc
            << " got 0x" << actual_crc;
        throw ProtocolError(oss.str());
    }

    Frame frame;
    frame.kind = static_cast<MessageKind>(header[3]);
    frame.sequence = le16_at(header, 4);
    frame.command = static_cast<Command>(header[6]);
    frame.status = static_cast<Status>(header[7]);
    frame.payload.assign(payload_and_crc.begin(), payload_and_crc.begin() + payload_length);
    return frame;
}

namespace binary {

void append_u8(Bytes& out, std::uint8_t value) {
    out.push_back(value);
}

void append_bool(Bytes& out, bool value) {
    out.push_back(value ? 1U : 0U);
}

void append_u16_le(Bytes& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void append_i16_le(Bytes& out, std::int16_t value) {
    append_u16_le(out, static_cast<std::uint16_t>(value));
}

void append_u32_le(Bytes& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

void append_i32_le(Bytes& out, std::int32_t value) {
    append_u32_le(out, static_cast<std::uint32_t>(value));
}

void append_u64_le(Bytes& out, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<std::uint8_t>((value >> static_cast<unsigned>(shift)) & 0xFFU));
    }
}

void append_string_u8(Bytes& out, const std::string& value) {
    if (value.size() > std::numeric_limits<std::uint8_t>::max()) {
        throw ProtocolError("string is too long for u8 length prefix");
    }
    append_u8(out, static_cast<std::uint8_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

std::uint8_t read_u8(const Bytes& in, std::size_t& offset) {
    ensure_available(in, offset, 1);
    return in[offset++];
}

bool read_bool(const Bytes& in, std::size_t& offset) {
    const auto value = read_u8(in, offset);
    if (value > 1U) {
        throw ProtocolError("invalid boolean value in payload");
    }
    return value == 1U;
}

std::uint16_t read_u16_le(const Bytes& in, std::size_t& offset) {
    ensure_available(in, offset, 2);
    const auto value = static_cast<std::uint16_t>(in[offset]) |
                       static_cast<std::uint16_t>(in[offset + 1] << 8U);
    offset += 2;
    return value;
}

std::int16_t read_i16_le(const Bytes& in, std::size_t& offset) {
    return static_cast<std::int16_t>(read_u16_le(in, offset));
}

std::uint32_t read_u32_le(const Bytes& in, std::size_t& offset) {
    ensure_available(in, offset, 4);
    const auto value = static_cast<std::uint32_t>(in[offset]) |
                       (static_cast<std::uint32_t>(in[offset + 1]) << 8U) |
                       (static_cast<std::uint32_t>(in[offset + 2]) << 16U) |
                       (static_cast<std::uint32_t>(in[offset + 3]) << 24U);
    offset += 4;
    return value;
}

std::int32_t read_i32_le(const Bytes& in, std::size_t& offset) {
    return static_cast<std::int32_t>(read_u32_le(in, offset));
}

std::uint64_t read_u64_le(const Bytes& in, std::size_t& offset) {
    ensure_available(in, offset, 8);
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i) {
        value |= (static_cast<std::uint64_t>(in[offset + static_cast<std::size_t>(i)]) << static_cast<unsigned>(8 * i));
    }
    offset += 8;
    return value;
}

std::string read_string_u8(const Bytes& in, std::size_t& offset) {
    const auto length = read_u8(in, offset);
    ensure_available(in, offset, length);
    std::string value(in.begin() + static_cast<std::ptrdiff_t>(offset),
                      in.begin() + static_cast<std::ptrdiff_t>(offset + length));
    offset += length;
    return value;
}

void require_consumed(const Bytes& in, std::size_t offset) {
    if (offset != in.size()) {
        throw ProtocolError("payload contains trailing bytes");
    }
}

} // namespace binary

} // namespace edds
