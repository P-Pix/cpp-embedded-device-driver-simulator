/**
 * @file logger.hpp
 * @brief Déclare le logger global et thread-safe du driver simulé.
 *
 * Il fournit un seuil de verbosité commun et peut dupliquer les messages vers un fichier de diagnostic.
 */

#pragma once

#include <fstream>
#include <mutex>
#include <optional>
#include <string>

namespace edds {

enum class LogLevel {
    Trace = 0,
    Debug,
    Info,
    Warn,
    Error,
    Off
};

/**
 * @brief Centralise les diagnostics du driver avec synchronisation entre threads.
 *
 * Le singleton protège par mutex le niveau et les sorties afin qu’une transaction concurrente
 * ne produise pas de lignes de log partiellement entrelacées.
 */

class Logger final {
public:
    static Logger& instance();

    void set_level(LogLevel level);
    void set_file(const std::string& path);
    void clear_file();
    void log(LogLevel level, const std::string& message);

private:
    Logger() = default;

    LogLevel level_{LogLevel::Info};
    std::mutex mutex_;
    std::optional<std::ofstream> file_;
};

[[nodiscard]] std::string to_string(LogLevel level);
void log_trace(const std::string& message);
void log_debug(const std::string& message);
void log_info(const std::string& message);
void log_warn(const std::string& message);
void log_error(const std::string& message);

} // namespace edds
