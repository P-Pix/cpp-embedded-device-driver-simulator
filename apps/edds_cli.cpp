/**
 * @file edds_cli.cpp
 * @brief Implémente le client en ligne de commande du driver EDDS.
 *
 * La CLI configure le transport, le logger et la politique de retry puis expose les lectures du périphérique sous forme textuelle.
 */

#include "edds/device_driver.hpp"
#include "edds/format.hpp"
#include "edds/logger.hpp"
#include "edds/unix_socket_transport.hpp"

#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Options {
    std::string socket_path{"/tmp/edds_device.sock"};
    std::string command{"all"};
    std::chrono::milliseconds timeout{250};
    std::uint8_t retries{2};
    int poll_count{1};
    std::chrono::milliseconds sleep_between_polls{500};
    std::uint16_t sample_rate_hz{10};
    bool debug{false};
    bool quiet{false};
    std::string log_file;
};

void print_usage(const char* argv0) {
    std::cout << "Usage: " << argv0 << " [options]\n\n"
              << "Options:\n"
              << "  --socket PATH          Unix domain socket path (default: /tmp/edds_device.sock)\n"
              << "  --command NAME         all, ping, temperature, battery, imu, gps, radio, reset, sample-rate\n"
              << "  --sample-rate HZ       Value used by --command sample-rate (default: 10)\n"
              << "  --timeout-ms N         Request timeout in milliseconds (default: 250)\n"
              << "  --retries N            Retry count after communication/protocol failures (default: 2)\n"
              << "  --poll N               Number of polling iterations (default: 1)\n"
              << "  --sleep-ms N           Delay between polling iterations (default: 500)\n"
              << "  --log-file PATH        Also write logs to a file\n"
              << "  --debug                Enable debug logs\n"
              << "  --quiet                Disable logs\n"
              << "  --help                 Show this message\n";
}

int parse_int(const std::string& value, const std::string& name, int min_value, int max_value) {
    char* end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0' || parsed < min_value || parsed > max_value) {
        throw std::invalid_argument("invalid value for " + name + ": " + value);
    }
    return static_cast<int>(parsed);
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto require_value = [&](const std::string& name) -> std::string {
            if (i + 1 >= argc) {
                throw std::invalid_argument("missing value after " + name);
            }
            return argv[++i];
        };

        if (arg == "--help") {
            print_usage(argv[0]);
            std::exit(0);
        } else if (arg == "--socket") {
            options.socket_path = require_value(arg);
        } else if (arg == "--command") {
            options.command = require_value(arg);
        } else if (arg == "--timeout-ms") {
            options.timeout = std::chrono::milliseconds(parse_int(require_value(arg), arg, 1, 60000));
        } else if (arg == "--retries") {
            options.retries = static_cast<std::uint8_t>(parse_int(require_value(arg), arg, 0, 10));
        } else if (arg == "--poll") {
            options.poll_count = parse_int(require_value(arg), arg, 1, 1000000);
        } else if (arg == "--sleep-ms") {
            options.sleep_between_polls = std::chrono::milliseconds(parse_int(require_value(arg), arg, 0, 60000));
        } else if (arg == "--sample-rate") {
            options.sample_rate_hz = static_cast<std::uint16_t>(parse_int(require_value(arg), arg, 1, 1000));
        } else if (arg == "--log-file") {
            options.log_file = require_value(arg);
        } else if (arg == "--debug") {
            options.debug = true;
        } else if (arg == "--quiet") {
            options.quiet = true;
        } else {
            throw std::invalid_argument("unknown option: " + arg);
        }
    }
    return options;
}

void print_line(const std::string& label, const std::string& value) {
    std::cout << label << ": " << value << '\n';
}

void run_single_command(edds::DeviceDriver& driver, const Options& options) {
    const auto& command = options.command;
    if (command == "ping") {
        print_line("device", edds::format_device_info(driver.ping()));
    } else if (command == "temperature") {
        print_line("temperature", edds::format_temperature(driver.read_temperature()));
    } else if (command == "battery") {
        print_line("battery", edds::format_battery(driver.read_battery()));
    } else if (command == "imu") {
        print_line("imu", edds::format_imu(driver.read_imu()));
    } else if (command == "gps") {
        print_line("gps", edds::format_gps(driver.read_gps()));
    } else if (command == "radio") {
        print_line("radio", edds::format_radio(driver.read_radio_status()));
    } else if (command == "reset") {
        driver.reset();
        print_line("reset", "ok");
    } else if (command == "sample-rate") {
        driver.set_sample_rate(options.sample_rate_hz);
        print_line("sample-rate", std::to_string(options.sample_rate_hz) + " Hz ok");
    } else if (command == "all") {
        print_line("device", edds::format_device_info(driver.ping()));
        std::vector<edds::Reading> readings;
        readings.emplace_back(driver.read_temperature());
        readings.emplace_back(driver.read_battery());
        readings.emplace_back(driver.read_imu());
        readings.emplace_back(driver.read_gps());
        readings.emplace_back(driver.read_radio_status());
        for (const auto& reading : readings) {
            print_line("reading", edds::format_reading(reading));
        }
    } else {
        throw std::invalid_argument("unsupported command: " + command);
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        const auto options = parse_options(argc, argv);
        if (options.quiet) {
            edds::Logger::instance().set_level(edds::LogLevel::Off);
        } else if (options.debug) {
            edds::Logger::instance().set_level(edds::LogLevel::Debug);
        }
        if (!options.log_file.empty()) {
            edds::Logger::instance().set_file(options.log_file);
        }

        auto transport = std::make_unique<edds::UnixSocketTransport>(options.socket_path);
        edds::DriverConfig config;
        config.request_timeout = options.timeout;
        config.retries = options.retries;
        edds::DeviceDriver driver(std::move(transport), config);
        driver.connect();

        for (int i = 0; i < options.poll_count; ++i) {
            if (options.poll_count > 1) {
                std::cout << "--- poll " << (i + 1) << '/' << options.poll_count << " ---\n";
            }
            run_single_command(driver, options);
            if (i + 1 < options.poll_count) {
                std::this_thread::sleep_for(options.sleep_between_polls);
            }
        }

        return 0;
    } catch (const std::exception& ex) {
        edds::log_error(ex.what());
        std::cerr << "error: " << ex.what() << '\n';
        return 1;
    }
}
