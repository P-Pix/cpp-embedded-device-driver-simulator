/**
 * @file logger.cpp
 * @brief Implémente le logger synchronisé utilisé par la bibliothèque et la CLI.
 *
 * Les écritures console et fichier sont sérialisées pour éviter l’entrelacement des messages concurrents.
 */

#include "edds/logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace edds {
namespace {

[[nodiscard]] std::string timestamp_utc() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    gmtime_r(&time, &tm);

    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

} // namespace

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::set_level(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    level_ = level;
}

void Logger::set_file(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream file(path, std::ios::app);
    if (!file) {
        throw std::runtime_error("failed to open log file: " + path);
    }
    file_.emplace(std::move(file));
}

void Logger::clear_file() {
    std::lock_guard<std::mutex> lock(mutex_);
    file_.reset();
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (level < level_ || level_ == LogLevel::Off) {
        return;
    }

    const auto line = timestamp_utc() + " [" + to_string(level) + "] " + message;
    std::cerr << line << '\n';
    if (file_.has_value()) {
        (*file_) << line << '\n';
        file_->flush();
    }
}

std::string to_string(LogLevel level) {
    switch (level) {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Off:
        return "OFF";
    }
    return "UNKNOWN";
}

void log_trace(const std::string& message) { Logger::instance().log(LogLevel::Trace, message); }
void log_debug(const std::string& message) { Logger::instance().log(LogLevel::Debug, message); }
void log_info(const std::string& message) { Logger::instance().log(LogLevel::Info, message); }
void log_warn(const std::string& message) { Logger::instance().log(LogLevel::Warn, message); }
void log_error(const std::string& message) { Logger::instance().log(LogLevel::Error, message); }

} // namespace edds
