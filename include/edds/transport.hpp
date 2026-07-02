#pragma once

#include "edds/types.hpp"

#include <chrono>

namespace edds {

class ITransport {
public:
    virtual ~ITransport() = default;

    virtual void connect() = 0;
    virtual void close() noexcept = 0;
    virtual void write_exact(const Bytes& bytes, std::chrono::milliseconds timeout) = 0;
    [[nodiscard]] virtual Bytes read_exact(std::size_t size, std::chrono::milliseconds timeout) = 0;
    [[nodiscard]] virtual bool is_open() const noexcept = 0;
};

} // namespace edds
