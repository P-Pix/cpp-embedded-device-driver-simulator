/**
 * @file format.cpp
 * @brief Implémente le formatage lisible des mesures et états du périphérique.
 *
 * La logique reste séparée du protocole afin de ne pas introduire de dépendance de présentation dans le driver.
 */

#include "edds/format.hpp"

#include <iomanip>
#include <sstream>
#include <type_traits>

namespace edds {
namespace {

template <typename T>
void append_optional(std::ostringstream& oss, const char* name, const std::optional<T>& value, const char* unit = "") {
    oss << name << '=';
    if (value.has_value()) {
        oss << *value << unit;
    } else {
        oss << "n/a";
    }
}

} // namespace

std::string format_device_info(const DeviceInfo& value) {
    std::ostringstream oss;
    oss << value.device_name << " fw=" << static_cast<int>(value.firmware_major)
        << '.' << static_cast<int>(value.firmware_minor)
        << " serial=" << value.serial_number;
    return oss.str();
}

std::string format_temperature(const TemperatureSample& value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "temperature=" << value.celsius << " C sample=" << value.sample_counter;
    return oss.str();
}

std::string format_battery(const BatteryStatus& value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "battery=" << value.voltage_v << " V percent=" << static_cast<int>(value.percent)
        << "% charging=" << (value.charging ? "yes" : "no")
        << " low=" << (value.low ? "yes" : "no");
    return oss.str();
}

std::string format_imu(const ImuSample& value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4)
        << "accel_mps2=[" << value.accel_mps2[0] << ',' << value.accel_mps2[1] << ',' << value.accel_mps2[2] << "] "
        << "gyro_dps=[" << value.gyro_dps[0] << ',' << value.gyro_dps[1] << ',' << value.gyro_dps[2] << "] "
        << "sample=" << value.sample_counter;
    return oss.str();
}

std::string format_gps(const GpsFix& value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(7);
    append_optional(oss, "lat", value.latitude_deg, " deg");
    oss << ' ';
    append_optional(oss, "lon", value.longitude_deg, " deg");
    oss << ' ' << std::setprecision(2);
    append_optional(oss, "alt", value.altitude_m, " m");
    oss << " sats=" << static_cast<int>(value.satellites)
        << " ts=" << value.timestamp_unix;
    return oss.str();
}

std::string format_radio(const RadioStatus& value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << "rssi=" << value.rssi_dbm << " dBm link=" << (value.link_up ? "up" : "down")
        << " rx=" << value.rx_packets << " tx=" << value.tx_packets;
    return oss.str();
}

std::string format_reading(const Reading& value) {
    return std::visit([](const auto& item) -> std::string {
        using T = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T, TemperatureSample>) {
            return format_temperature(item);
        } else if constexpr (std::is_same_v<T, BatteryStatus>) {
            return format_battery(item);
        } else if constexpr (std::is_same_v<T, ImuSample>) {
            return format_imu(item);
        } else if constexpr (std::is_same_v<T, GpsFix>) {
            return format_gps(item);
        } else {
            return format_radio(item);
        }
    }, value);
}

} // namespace edds
