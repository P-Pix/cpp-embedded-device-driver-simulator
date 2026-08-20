/**
 * @file types.hpp
 * @brief Définit les types métier représentant les mesures et états du périphérique.
 *
 * Les structures typées constituent la frontière publique du driver après décodage des payloads binaires.
 */

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace edds {

using Bytes = std::vector<std::uint8_t>;

struct DeviceInfo {
    std::string device_name;
    std::uint8_t firmware_major{};
    std::uint8_t firmware_minor{};
    std::uint32_t serial_number{};
};

struct TemperatureSample {
    double celsius{};
    std::uint64_t sample_counter{};
};

struct BatteryStatus {
    double voltage_v{};
    std::uint8_t percent{};
    bool charging{};
    bool low{};
};

struct ImuSample {
    std::array<double, 3> accel_mps2{};
    std::array<double, 3> gyro_dps{};
    std::uint64_t sample_counter{};
};

/**
 * @brief Représente une mesure GPS pouvant ne pas contenir de position valide.
 *
 * Les coordonnées et l’altitude utilisent std::optional afin de distinguer explicitement
 * l’absence de fix d’une valeur numérique légitime.
 */

struct GpsFix {
    std::optional<double> latitude_deg;
    std::optional<double> longitude_deg;
    std::optional<double> altitude_m;
    std::uint8_t satellites{};
    std::uint64_t timestamp_unix{};
};

struct RadioStatus {
    double rssi_dbm{};
    bool link_up{};
    std::uint32_t rx_packets{};
    std::uint32_t tx_packets{};
};

using Reading = std::variant<TemperatureSample, BatteryStatus, ImuSample, GpsFix, RadioStatus>;

} // namespace edds
