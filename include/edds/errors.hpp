/**
 * @file errors.hpp
 * @brief Définit la hiérarchie d’exceptions contrôlées exposée par la bibliothèque driver.
 *
 * Les catégories distinguent les erreurs de transport, de délai, de protocole et les statuts d’erreur renvoyés par le périphérique.
 */

#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace edds {

class DriverError : public std::runtime_error {
public:
    explicit DriverError(const std::string& message) : std::runtime_error(message) {}
};

class TimeoutError final : public DriverError {
public:
    explicit TimeoutError(const std::string& message) : DriverError(message) {}
};

class TransportError final : public DriverError {
public:
    explicit TransportError(const std::string& message) : DriverError(message) {}
};

class ProtocolError final : public DriverError {
public:
    explicit ProtocolError(const std::string& message) : DriverError(message) {}
};

class DeviceError final : public DriverError {
public:
    DeviceError(std::uint8_t status_code, const std::string& message)
        : DriverError(message), status_code_(status_code) {}

    [[nodiscard]] std::uint8_t status_code() const noexcept { return status_code_; }

private:
    std::uint8_t status_code_{};
};

} // namespace edds
