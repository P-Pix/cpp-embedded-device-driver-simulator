/**
 * @file device_driver.cpp
 * @brief Implémente l’orchestration des commandes et la politique de robustesse du driver.
 *
 * Ce fichier traduit les réponses binaires en types métier et applique les retries sur les fautes de communication explicitement récupérables.
 */

#include "edds/device_driver.hpp"

#include "edds/errors.hpp"
#include "edds/logger.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <utility>

namespace edds {
namespace {

constexpr double StandardGravity = 9.80665;

[[nodiscard]] std::string status_message(Status status) {
    return "device returned status " + to_string(status);
}

void ensure_ok_response(const Frame& response) {
    if (response.kind != MessageKind::Response) {
        throw ProtocolError("received a non-response frame");
    }
    if (response.status != Status::Ok) {
        throw DeviceError(static_cast<std::uint8_t>(response.status), status_message(response.status));
    }
}

} // namespace

DeviceDriver::DeviceDriver(std::unique_ptr<ITransport> transport, DriverConfig config)
    : transport_(std::move(transport)), config_(config) {
    if (!transport_) {
        throw DriverError("DeviceDriver requires a transport instance");
    }
}

DeviceDriver::~DeviceDriver() {
    close();
}

void DeviceDriver::connect() {
    std::lock_guard<std::mutex> lock(mutex_);
    transport_->connect();
}

void DeviceDriver::close() noexcept {
    if (transport_) {
        transport_->close();
    }
}

bool DeviceDriver::is_open() const noexcept {
    return transport_ && transport_->is_open();
}

std::uint16_t DeviceDriver::allocate_sequence() noexcept {
    const auto value = next_sequence_++;
    if (next_sequence_ == 0) {
        next_sequence_ = 1;
    }
    return value;
}

/**
 * @brief Reconstitue une trame réponse en lisant d’abord l’entête puis la longueur annoncée.
 *
 * La taille de payload est validée par ProtocolCodec avant de demander le reste du flux, ce qui
 * évite qu’une longueur non bornée issue du pair pilote directement une allocation.
 * @return Trame entièrement décodée et validée.
 * @throws DriverError En cas d’I/O incomplète ou de trame invalide.
 */

Frame DeviceDriver::receive_frame() {
    auto header = transport_->read_exact(ProtocolCodec::HeaderSize, config_.request_timeout);
    const auto payload_length = ProtocolCodec::payload_length_from_header(header);
    auto body = transport_->read_exact(static_cast<std::size_t>(payload_length) + ProtocolCodec::CrcSize,
                                       config_.request_timeout);
    return ProtocolCodec::decode_from_parts(header, body);
}

/**
 * @brief Exécute une transaction protocolaire complète avec politique de retry bornée.
 *
 * La requête conserve le même numéro de séquence pendant toutes les tentatives. Les timeouts,
 * erreurs de protocole et réponses BUSY sont traités comme récupérables jusqu’à épuisement de
 * la configuration ; les autres statuts périphérique sont remontés immédiatement.
 *
 * @param command Commande EDDS à envoyer.
 * @param payload Payload déjà sérialisé selon la commande.
 * @return Réponse validée correspondant à la commande et à la séquence émises.
 * @throws DriverError Lorsque la transaction ne peut pas aboutir dans la politique configurée.
 */

Frame DeviceDriver::transact(Command command, const Bytes& payload) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!transport_->is_open()) {
        transport_->connect();
    }

    const auto sequence = allocate_sequence();
    const Frame request{MessageKind::Request, sequence, command, Status::Ok, payload};
    const auto encoded_request = ProtocolCodec::encode(request);
    const auto attempts = static_cast<unsigned>(config_.retries) + 1U;

    for (unsigned attempt = 1; attempt <= attempts; ++attempt) {
        try {
            log_debug("TX " + to_string(command) + " seq=" + std::to_string(sequence) +
                      " attempt=" + std::to_string(attempt));
            transport_->write_exact(encoded_request, config_.request_timeout);
            auto response = receive_frame();

            if (response.sequence != sequence) {
                throw ProtocolError("response sequence does not match request sequence");
            }
            if (response.command != command) {
                throw ProtocolError("response command does not match request command");
            }

            if (response.status == Status::Busy && attempt < attempts) {
                log_warn("device busy, retrying " + to_string(command));
                continue;
            }

            ensure_ok_response(response);
            return response;
        } catch (const TimeoutError& ex) {
            log_warn(std::string("timeout during ") + to_string(command) + ": " + ex.what());
            transport_->close();
            if (attempt == attempts) {
                throw;
            }
            transport_->connect();
        } catch (const ProtocolError& ex) {
            log_warn(std::string("protocol error during ") + to_string(command) + ": " + ex.what());
            transport_->close();
            if (attempt == attempts) {
                throw;
            }
            transport_->connect();
        }
    }

    throw DriverError("unreachable transaction state");
}

DeviceInfo DeviceDriver::ping() {
    const auto response = transact(Command::Ping);
    std::size_t offset = 0;
    DeviceInfo info;
    info.firmware_major = binary::read_u8(response.payload, offset);
    info.firmware_minor = binary::read_u8(response.payload, offset);
    info.serial_number = binary::read_u32_le(response.payload, offset);
    info.device_name = binary::read_string_u8(response.payload, offset);
    binary::require_consumed(response.payload, offset);
    return info;
}

TemperatureSample DeviceDriver::read_temperature() {
    const auto response = transact(Command::GetTemperature);
    std::size_t offset = 0;
    TemperatureSample sample;
    sample.celsius = static_cast<double>(binary::read_i16_le(response.payload, offset)) / 100.0;
    sample.sample_counter = binary::read_u64_le(response.payload, offset);
    binary::require_consumed(response.payload, offset);
    return sample;
}

BatteryStatus DeviceDriver::read_battery() {
    const auto response = transact(Command::GetBattery);
    std::size_t offset = 0;
    BatteryStatus status;
    status.voltage_v = static_cast<double>(binary::read_u16_le(response.payload, offset)) / 1000.0;
    status.percent = binary::read_u8(response.payload, offset);
    const auto flags = binary::read_u8(response.payload, offset);
    status.charging = (flags & 0x01U) != 0;
    status.low = (flags & 0x02U) != 0;
    binary::require_consumed(response.payload, offset);
    return status;
}

ImuSample DeviceDriver::read_imu() {
    const auto response = transact(Command::GetImu);
    std::size_t offset = 0;
    ImuSample sample;
    for (std::size_t i = 0; i < sample.accel_mps2.size(); ++i) {
        sample.accel_mps2[i] = static_cast<double>(binary::read_i16_le(response.payload, offset)) * StandardGravity / 1000.0;
    }
    for (std::size_t i = 0; i < sample.gyro_dps.size(); ++i) {
        sample.gyro_dps[i] = static_cast<double>(binary::read_i16_le(response.payload, offset)) / 100.0;
    }
    sample.sample_counter = binary::read_u64_le(response.payload, offset);
    binary::require_consumed(response.payload, offset);
    return sample;
}

GpsFix DeviceDriver::read_gps() {
    const auto response = transact(Command::GetGps);
    std::size_t offset = 0;
    GpsFix fix;
    const auto has_fix = binary::read_bool(response.payload, offset);
    const auto lat_e7 = binary::read_i32_le(response.payload, offset);
    const auto lon_e7 = binary::read_i32_le(response.payload, offset);
    const auto alt_mm = binary::read_i32_le(response.payload, offset);
    fix.satellites = binary::read_u8(response.payload, offset);
    fix.timestamp_unix = binary::read_u64_le(response.payload, offset);
    binary::require_consumed(response.payload, offset);

    if (has_fix) {
        fix.latitude_deg = static_cast<double>(lat_e7) / 10000000.0;
        fix.longitude_deg = static_cast<double>(lon_e7) / 10000000.0;
        fix.altitude_m = static_cast<double>(alt_mm) / 1000.0;
    }
    return fix;
}

RadioStatus DeviceDriver::read_radio_status() {
    const auto response = transact(Command::GetRadioStatus);
    std::size_t offset = 0;
    RadioStatus status;
    status.rssi_dbm = static_cast<double>(binary::read_i16_le(response.payload, offset)) / 10.0;
    status.link_up = binary::read_bool(response.payload, offset);
    status.rx_packets = binary::read_u32_le(response.payload, offset);
    status.tx_packets = binary::read_u32_le(response.payload, offset);
    binary::require_consumed(response.payload, offset);
    return status;
}

void DeviceDriver::set_sample_rate(std::uint16_t hz) {
    Bytes payload;
    binary::append_u16_le(payload, hz);
    (void)transact(Command::SetSampleRate, payload);
}

void DeviceDriver::reset() {
    (void)transact(Command::Reset);
}

} // namespace edds
