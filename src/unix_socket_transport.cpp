/**
 * @file unix_socket_transport.cpp
 * @brief Implémente les I/O exactes sur socket de domaine Unix avec timeout.
 *
 * La ressource système est gérée en RAII et les appels poll/send/recv sont convertis en erreurs de transport explicites.
 */

#include "edds/unix_socket_transport.hpp"

#include "edds/errors.hpp"

#include <cerrno>
#include <cstring>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace edds {
namespace {

[[nodiscard]] std::string errno_message(const std::string& prefix) {
    return prefix + ": " + std::strerror(errno);
}

} // namespace

UnixSocketTransport::UnixSocketTransport(std::string socket_path)
    : socket_path_(std::move(socket_path)) {}

UnixSocketTransport::~UnixSocketTransport() {
    close();
}

UnixSocketTransport::UnixSocketTransport(UnixSocketTransport&& other) noexcept
    : socket_path_(std::move(other.socket_path_)), fd_(other.fd_) {
    other.fd_ = -1;
}

UnixSocketTransport& UnixSocketTransport::operator=(UnixSocketTransport&& other) noexcept {
    if (this != &other) {
        close();
        socket_path_ = std::move(other.socket_path_);
        fd_ = other.fd_;
        other.fd_ = -1;
    }
    return *this;
}

void UnixSocketTransport::connect() {
    if (is_open()) {
        return;
    }

    if (socket_path_.empty()) {
        throw TransportError("socket path is empty");
    }

    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        throw TransportError(errno_message("socket creation failed"));
    }

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (socket_path_.size() >= sizeof(addr.sun_path)) {
        ::close(fd);
        throw TransportError("socket path is too long for sockaddr_un");
    }
    std::strncpy(addr.sun_path, socket_path_.c_str(), sizeof(addr.sun_path) - 1);

    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        const auto message = errno_message("connect failed to " + socket_path_);
        ::close(fd);
        throw TransportError(message);
    }

    fd_ = fd;
}

void UnixSocketTransport::close() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

bool UnixSocketTransport::is_open() const noexcept {
    return fd_ >= 0;
}

void UnixSocketTransport::wait_for_readable(std::chrono::milliseconds timeout) const {
    if (!is_open()) {
        throw TransportError("transport is not connected");
    }

    pollfd pfd{};
    pfd.fd = fd_;
    pfd.events = POLLIN;

    while (true) {
        const int rc = ::poll(&pfd, 1, static_cast<int>(timeout.count()));
        if (rc > 0) {
            if ((pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
                throw TransportError("socket became unreadable");
            }
            if ((pfd.revents & POLLIN) != 0) {
                return;
            }
        } else if (rc == 0) {
            throw TimeoutError("read timeout");
        } else if (errno != EINTR) {
            throw TransportError(errno_message("poll read failed"));
        }
    }
}

void UnixSocketTransport::wait_for_writable(std::chrono::milliseconds timeout) const {
    if (!is_open()) {
        throw TransportError("transport is not connected");
    }

    pollfd pfd{};
    pfd.fd = fd_;
    pfd.events = POLLOUT;

    while (true) {
        const int rc = ::poll(&pfd, 1, static_cast<int>(timeout.count()));
        if (rc > 0) {
            if ((pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
                throw TransportError("socket became unwritable");
            }
            if ((pfd.revents & POLLOUT) != 0) {
                return;
            }
        } else if (rc == 0) {
            throw TimeoutError("write timeout");
        } else if (errno != EINTR) {
            throw TransportError(errno_message("poll write failed"));
        }
    }
}

/**
 * @brief Écrit toute la trame malgré les écritures partielles possibles d’une socket stream.
 *
 * MSG_NOSIGNAL est utilisé lorsqu’il est disponible afin qu’une fermeture distante soit traitée
 * comme une erreur C++ plutôt que comme un SIGPIPE terminant le processus.
 * @param bytes Données à transmettre.
 * @param timeout Timeout appliqué aux attentes de disponibilité en écriture.
 */

void UnixSocketTransport::write_exact(const Bytes& bytes, std::chrono::milliseconds timeout) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        wait_for_writable(timeout);
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        const auto sent = ::send(fd_, bytes.data() + offset, bytes.size() - offset, flags);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw TransportError(errno_message("send failed"));
        }
        if (sent == 0) {
            throw TransportError("send returned zero bytes");
        }
        offset += static_cast<std::size_t>(sent);
    }
}

Bytes UnixSocketTransport::read_exact(std::size_t size, std::chrono::milliseconds timeout) {
    Bytes out(size);
    std::size_t offset = 0;
    while (offset < size) {
        wait_for_readable(timeout);
        const auto received = ::recv(fd_, out.data() + offset, size - offset, 0);
        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw TransportError(errno_message("recv failed"));
        }
        if (received == 0) {
            throw TransportError("peer closed connection");
        }
        offset += static_cast<std::size_t>(received);
    }
    return out;
}

} // namespace edds
