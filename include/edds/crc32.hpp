#pragma once

#include "edds/types.hpp"

#include <cstddef>
#include <cstdint>

namespace edds {

[[nodiscard]] std::uint32_t crc32(const std::uint8_t* data, std::size_t size) noexcept;
[[nodiscard]] std::uint32_t crc32(const Bytes& bytes) noexcept;

} // namespace edds
