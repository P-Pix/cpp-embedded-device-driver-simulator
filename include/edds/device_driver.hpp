/**
 * @file device_driver.hpp
 * @brief Déclare l’API haut niveau du driver du périphérique embarqué simulé.
 *
 * Le driver masque le protocole binaire et le transport derrière des opérations typées.
 * Il centralise également les timeouts, les retries et la corrélation des réponses par numéro de séquence.
 */

#pragma once

#include "edds/protocol.hpp"
#include "edds/transport.hpp"
#include "edds/types.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>

namespace edds {

/**
 * @brief Configure les limites temporelles et le nombre de reprises d’une transaction.
 *
 * Le nombre de retries s’ajoute à la tentative initiale. La même séquence est conservée
 * pendant les reprises d’une transaction afin de corréler une réponse retardée.
 */
struct DriverConfig {
    std::chrono::milliseconds request_timeout{250};
    std::uint8_t retries{2};
};

/**
 * @brief Fournit l’API haut niveau de communication avec le périphérique simulé.
 *
 * Objectif projet :
 * Masquer le transport et le protocole binaire derrière des lectures typées de capteurs.
 * Les opérations publiques sont sérialisées par mutex afin qu’une instance partagée ne
 * mélange pas les requêtes/réponses concurrentes sur le même flux.
 *
 * Interagit avec :
 * - ITransport pour les I/O exactes avec timeout ;
 * - ProtocolCodec pour l’encodage et la validation des trames ;
 * - les structures DeviceInfo, TemperatureSample, BatteryStatus, ImuSample, GpsFix et RadioStatus.
 */
class DeviceDriver final {
  public:
    DeviceDriver(std::unique_ptr<ITransport> transport, DriverConfig config = {});
    ~DeviceDriver();

    DeviceDriver(const DeviceDriver &) = delete;
    DeviceDriver &operator=(const DeviceDriver &) = delete;
    DeviceDriver(DeviceDriver &&) noexcept = default;
    DeviceDriver &operator=(DeviceDriver &&) noexcept = default;

    /**
     * @brief Ouvre le transport configuré vers le périphérique.
     *
     * @throws DriverError Une erreur spécialisée peut remonter si le transport ne peut pas être ouvert.
     */
    void connect();
    void close() noexcept;
    [[nodiscard]] bool is_open() const noexcept;

    /**
     * @brief Vérifie la communication et retourne l’identité du périphérique.
     *
     * La réponse est décodée dans une structure typée après validation du statut et de la trame.
     *
     * @return Informations de nom, version firmware et numéro de série.
     * @throws DriverError En cas d’échec de communication, de protocole ou de statut périphérique.
     */
    [[nodiscard]] DeviceInfo ping();

    /**
     * @brief Lit l’échantillon de température courant.
     * @return Température en degrés Celsius accompagnée du compteur d’échantillon.
     * @throws DriverError En cas d’échec de transaction ou de payload invalide.
     */
    [[nodiscard]] TemperatureSample read_temperature();

    /**
     * @brief Lit l’état électrique de la batterie simulée.
     * @return Tension, pourcentage de charge et indicateurs charging/low décodés.
     * @throws DriverError En cas d’échec de transaction ou de payload invalide.
     */
    [[nodiscard]] BatteryStatus read_battery();

    /**
     * @brief Lit le dernier échantillon de l’unité inertielle.
     * @return Accélérations, vitesses angulaires et compteur d’échantillon.
     * @throws DriverError En cas d’échec de transaction ou de payload invalide.
     */
    [[nodiscard]] ImuSample read_imu();

    /**
     * @brief Lit l’état de positionnement GPS du périphérique.
     *
     * Les coordonnées sont optionnelles lorsque le simulateur indique qu’aucun fix n’est disponible.
     *
     * @return Fix GPS décodé avec nombre de satellites et timestamp.
     * @throws DriverError En cas d’échec de transaction ou de payload invalide.
     */
    [[nodiscard]] GpsFix read_gps();

    /**
     * @brief Lit l’état courant de la liaison radio simulée.
     * @return RSSI, état de lien et compteurs de paquets reçus/émis.
     * @throws DriverError En cas d’échec de transaction ou de payload invalide.
     */
    [[nodiscard]] RadioStatus read_radio_status();

    /**
     * @brief Demande au périphérique de modifier sa fréquence d’échantillonnage.
     * @param hz Fréquence transmise au firmware simulé, en hertz.
     * @throws DriverError Si le périphérique refuse la commande ou si la transaction échoue.
     */
    void set_sample_rate(std::uint16_t hz);

    /**
     * @brief Demande une réinitialisation du périphérique simulé.
     * @throws DriverError Si la commande est refusée ou si la transaction échoue.
     */
    void reset();

  private:
    std::unique_ptr<ITransport> transport_;
    DriverConfig config_;
    std::uint16_t next_sequence_{1};
    mutable std::mutex mutex_;

    [[nodiscard]] Frame transact(Command command, const Bytes &payload = {});
    [[nodiscard]] Frame receive_frame();
    [[nodiscard]] std::uint16_t allocate_sequence() noexcept;
};

} // namespace edds
