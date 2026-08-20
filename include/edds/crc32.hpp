/**
 * @file crc32.hpp
 * @brief Déclare le calcul CRC-32 utilisé pour vérifier l’intégrité des trames binaires.
 *
 * Le checksum est partagé par le codec de protocole et les tests de robustesse du driver.
 */

#pragma once

#include "edds/types.hpp"

#include <cstddef>
#include <cstdint>

namespace edds {

[[nodiscard]] std::uint32_t crc32(const std::uint8_t* data, std::size_t size) noexcept;
[[nodiscard]] std::uint32_t crc32(const Bytes& bytes) noexcept;

} // namespace edds
