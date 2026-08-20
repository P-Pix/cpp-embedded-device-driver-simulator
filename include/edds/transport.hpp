/**
 * @file transport.hpp
 * @brief Définit l’abstraction de transport injectée dans le driver.
 *
 * Cette interface découple les opérations métier du support d’I/O réel et permet l’utilisation de mocks dans les tests.
 */

#pragma once

#include "edds/types.hpp"

#include <chrono>

namespace edds {

/**
 * @brief Contrat minimal d’I/O utilisé par DeviceDriver.
 *
 * Objectif projet :
 * Découpler le driver du support physique de communication. Les implémentations garantissent
 * des lectures/écritures exactes ou signalent explicitement timeout/erreur au lieu de livrer
 * silencieusement une trame partielle.
 */
class ITransport {
  public:
    virtual ~ITransport() = default;

    virtual void connect() = 0;
    virtual void close() noexcept = 0;
    /**
     * @brief Écrit la totalité du buffer dans le délai demandé.
     * @param bytes Octets de trame à transmettre.
     * @param timeout Délai maximal utilisé par l’implémentation pour les attentes d’I/O.
     * @throws DriverError Si l’écriture ne peut pas être menée à terme.
     */
    virtual void write_exact(const Bytes &bytes, std::chrono::milliseconds timeout) = 0;

    /**
     * @brief Lit exactement le nombre d’octets attendu.
     * @param size Nombre d’octets à restituer.
     * @param timeout Délai maximal utilisé par l’implémentation pour les attentes d’I/O.
     * @return Buffer de taille exactement égale à size.
     * @throws DriverError En cas de timeout, fermeture du pair ou erreur système.
     */
    [[nodiscard]] virtual Bytes read_exact(std::size_t size, std::chrono::milliseconds timeout) = 0;
    [[nodiscard]] virtual bool is_open() const noexcept = 0;
};

} // namespace edds
