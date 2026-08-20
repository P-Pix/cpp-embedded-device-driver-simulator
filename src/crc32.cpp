/**
 * @file crc32.cpp
 * @brief Implémente le calcul CRC-32 du protocole EDDS.
 *
 * Le calcul est déterministe et ne dépend d’aucun état global mutable.
 */

#include "edds/crc32.hpp"

#include <array>

namespace edds {
namespace {

constexpr std::uint32_t Polynomial = 0xEDB88320U;

constexpr std::array<std::uint32_t, 256> make_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        std::uint32_t c = i;
        for (int j = 0; j < 8; ++j) {
            c = (c & 1U) ? (Polynomial ^ (c >> 1U)) : (c >> 1U);
        }
        table[i] = c;
    }
    return table;
}

constexpr auto CrcTable = make_table();

} // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) noexcept {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t i = 0; i < size; ++i) {
        const auto index = static_cast<std::uint8_t>((crc ^ data[i]) & 0xFFU);
        crc = CrcTable[index] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

std::uint32_t crc32(const Bytes& bytes) noexcept {
    return crc32(bytes.data(), bytes.size());
}

} // namespace edds
