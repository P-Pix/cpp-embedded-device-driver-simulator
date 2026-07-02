#pragma once

#include "edds/transport.hpp"

#include <string>

namespace edds {

class UnixSocketTransport final : public ITransport {
public:
    explicit UnixSocketTransport(std::string socket_path);
    ~UnixSocketTransport() override;

    UnixSocketTransport(const UnixSocketTransport&) = delete;
    UnixSocketTransport& operator=(const UnixSocketTransport&) = delete;
    UnixSocketTransport(UnixSocketTransport&& other) noexcept;
    UnixSocketTransport& operator=(UnixSocketTransport&& other) noexcept;

    void connect() override;
    void close() noexcept override;
    void write_exact(const Bytes& bytes, std::chrono::milliseconds timeout) override;
    [[nodiscard]] Bytes read_exact(std::size_t size, std::chrono::milliseconds timeout) override;
    [[nodiscard]] bool is_open() const noexcept override;

private:
    std::string socket_path_;
    int fd_{-1};

    void wait_for_readable(std::chrono::milliseconds timeout) const;
    void wait_for_writable(std::chrono::milliseconds timeout) const;
};

} // namespace edds
