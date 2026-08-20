/**
 * @file format.hpp
 * @brief Déclare les fonctions de présentation textuelle des données capteurs.
 *
 * Ces helpers sont destinés à la couche CLI et évitent de mélanger formatage utilisateur et logique de communication.
 */

#pragma once

#include "edds/types.hpp"

#include <string>

namespace edds {

[[nodiscard]] std::string format_device_info(const DeviceInfo& value);
[[nodiscard]] std::string format_temperature(const TemperatureSample& value);
[[nodiscard]] std::string format_battery(const BatteryStatus& value);
[[nodiscard]] std::string format_imu(const ImuSample& value);
[[nodiscard]] std::string format_gps(const GpsFix& value);
[[nodiscard]] std::string format_radio(const RadioStatus& value);
[[nodiscard]] std::string format_reading(const Reading& value);

} // namespace edds
