#include "src/database.hpp"
#include "src/database_initializer.hpp"
#include "src/ui/menu.hpp"
#include "src/web/web_server.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
    volatile std::sig_atomic_t signal_stop = 0;

    void on_interrupt(int) {
        signal_stop = 1;
    }

    std::string env_or(const char *key, const std::string &fallback) {
        const char *value = std::getenv(key);
        return (value != nullptr && value[0] != '\0') ? value : fallback;
    }

    int parse_port(const std::string &value) {
        try {
            size_t used = 0;
            const long long parsed = std::stoll(value, &used, 10);
            if (used == value.size() && parsed >= 1 && parsed <= 65535) {
                return static_cast<int>(parsed);
            }
        } catch (const std::exception &) {
            // Fall through to unified error message below.
        }
        throw std::invalid_argument("Invalid port number (expected 1-65535).");
    }
}

int main(int argc, char **argv) {
    try {
        bool web_mode = false;
        bool port_specified = false;
        int port = 8080;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--web") {
                web_mode = true;
            } else if (arg == "--port") {
                if (++i >= argc) {
                    throw std::invalid_argument("Missing port number after --port.");
                }
                port = parse_port(argv[i]);
                port_specified = true;
            } else if (arg == "--help" || arg == "-h") {
                std::cout << "Usage: BusStation [--web] [--port 8080]\n" << "Optional env vars: BUS_DB_USER, BUS_DB_PASSWORD\n";
                return 0;
            } else {
                throw std::invalid_argument("Unknown option: " + arg);
            }
        }

        if (port_specified && !web_mode) {
            throw std::invalid_argument("--port can only be used together with --web.");
        }

        const std::string db_user = env_or("BUS_DB_USER", "root");
        const std::string db_password = env_or("BUS_DB_PASSWORD", "root");

        DatabaseInitializer initializer(db_user, db_password);
        initializer.ensure_initialized();

        Database database(db_user, db_password);
        if (!web_mode) {
            Menu menu(database);
            menu.run();
            return 0;
        }

        WebServer server(database);
        signal_stop = 0;
        std::signal(SIGINT, on_interrupt);
        std::signal(SIGTERM, on_interrupt);

        std::atomic<bool> ended{false};
        std::thread watcher([&]() {
            while (!ended && !signal_stop) {
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
            if (signal_stop) {
                server.stop();
            }
        });

        bool ok = false;
        try {
            ok = server.run("127.0.0.1", port);
        } catch (...) {
            ended = true;
            watcher.join();
            throw;
        }

        ended = true;
        watcher.join();

        if (!ok && !signal_stop) {
            std::cerr << "Failed to start HTTP server on port " << port << ".\n";
            return 1;
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}