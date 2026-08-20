/**
 * @file protocol.hpp
 * @brief Définit le protocole binaire, le modèle de trame et les primitives de sérialisation.
 *
 * Le codec valide la structure, la version, la taille du payload et le CRC avant de livrer une trame au driver.
 */

#pragma once

#include "edds/types.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace edds {

enum class MessageKind : std::uint8_t { Request = 0x01, Response = 0x02 };

enum class Command : std::uint8_t {
    Ping = 0x01,
    GetTemperature = 0x10,
    GetBattery = 0x11,
    GetImu = 0x12,
    GetGps = 0x13,
    GetRadioStatus = 0x14,
    SetSampleRate = 0x20,
    Reset = 0x30
};

enum class Status : std::uint8_t {
    Ok = 0x00,
    UnknownCommand = 0x01,
    BadPayload = 0x02,
    CrcError = 0x03,
    Busy = 0x04,
    InternalError = 0x05
};

/**
 * @brief Représente une trame EDDS décodée indépendamment de sa représentation binaire.
 */
struct Frame {
    MessageKind kind{MessageKind::Request};
    std::uint16_t sequence{};
    Command command{Command::Ping};
    Status status{Status::Ok};
    Bytes payload;
};

[[nodiscard]] std::string to_string(MessageKind kind);
[[nodiscard]] std::string to_string(Command command);
[[nodiscard]] std::string to_string(Status status);

/**
 * @brief Sérialise et valide les trames du protocole EDDS.
 *
 * Le codec refuse notamment magic/version invalides, tailles hors limite et CRC incorrects.
 * Cette validation est effectuée avant que le payload soit interprété comme donnée capteur.
 */
class ProtocolCodec final {
  public:
    static constexpr std::uint8_t Magic0 = 0xED;
    static constexpr std::uint8_t Magic1 = 0xD5;
    static constexpr std::uint8_t Version = 0x01;
    static constexpr std::size_t HeaderSize = 10;
    static constexpr std::size_t CrcSize = 4;
    static constexpr std::size_t MaxPayloadSize = 4096;

    /**
     * @brief Encode une trame logique vers sa représentation wire.
     * @param frame Trame à sérialiser.
     * @return Octets complets incluant entête, payload et CRC.
     * @throws ProtocolError Si le payload dépasse la limite du protocole.
     */
    [[nodiscard]] static Bytes encode(const Frame &frame);

    /**
     * @brief Valide et décode une trame binaire complète.
     * @param bytes Trame reçue, CRC compris.
     * @return Structure Frame exploitable par le driver.
     * @throws ProtocolError Si la structure, la taille, les identifiants ou le CRC sont invalides.
     */
    [[nodiscard]] static Frame decode(const Bytes &bytes);

    /**
     * @brief Extrait une longueur de payload après validation minimale de l’entête fixe.
     * @param header Entête reçu depuis le transport.
     * @return Longueur annoncée, déjà contrôlée contre MaxPayloadSize.
     * @throws ProtocolError Si l’entête est incomplet ou annonce une taille interdite.
     */
    [[nodiscard]] static std::uint16_t payload_length_from_header(const Bytes &header);
    [[nodiscard]] static Frame decode_from_parts(const Bytes &header, const Bytes &payload_and_crc);
};

/**
 * @brief Regroupe les primitives little-endian utilisées pour les payloads de commandes.
 *
 * Les fonctions de lecture avancent un offset contrôlé et signalent les dépassements plutôt que
 * de lire au-delà du buffer reçu.
 */
namespace binary {

void append_u8(Bytes &out, std::uint8_t value);
void append_bool(Bytes &out, bool value);
void append_u16_le(Bytes &out, std::uint16_t value);
void append_i16_le(Bytes &out, std::int16_t value);
void append_u32_le(Bytes &out, std::uint32_t value);
void append_i32_le(Bytes &out, std::int32_t value);
void append_u64_le(Bytes &out, std::uint64_t value);
void append_string_u8(Bytes &out, const std::string &value);

[[nodiscard]] std::uint8_t read_u8(const Bytes &in, std::size_t &offset);
[[nodiscard]] bool read_bool(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::uint16_t read_u16_le(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::int16_t read_i16_le(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::uint32_t read_u32_le(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::int32_t read_i32_le(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::uint64_t read_u64_le(const Bytes &in, std::size_t &offset);
[[nodiscard]] std::string read_string_u8(const Bytes &in, std::size_t &offset);

void require_consumed(const Bytes &in, std::size_t offset);

} // namespace binary

} // namespace edds
