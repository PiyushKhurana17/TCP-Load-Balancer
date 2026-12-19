// ============================================================
//  TCP Load Balancer — Main Entry Point
//
//  Usage:
//    lb.exe [options]
//
//  Options:
//    --port <port>         Listen port (default: 8080)
//    --algorithm <algo>    LB algorithm: rr or lc (default: rr)
//    --health-interval <s> Health check interval in seconds (default: 3)
//    --backends <list>     Comma-separated backends (default: localhost:9001-9003)
//
//  Examples:
//    lb.exe
//    lb.exe --port 8080 --algorithm lc
//    lb.exe --backends 127.0.0.1:9001,127.0.0.1:9002
// ============================================================

#include "load_balancer.h"
#include "logger.h"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <csignal>

// Global pointer for signal handler
static LoadBalancer* g_lb = nullptr;

// ─────────────────────────────────────────────
//  Signal Handler for Ctrl+C (Graceful Shutdown)
//
//  When the user presses Ctrl+C, the OS sends
//  SIGINT to our process. We catch it to perform
//  a clean shutdown instead of abrupt termination.
// ─────────────────────────────────────────────
void signalHandler(int signal) {
    if (signal == SIGINT) {
        std::cout << "\n\033[1;33m[SIGINT] Shutting down gracefully...\033[0m\n";
        if (g_lb) {
            g_lb->stop();
        }
    }
}

// ─────────────────────────────────────────────
//  Parse Backend List String
//  Input: "127.0.0.1:9001,127.0.0.1:9002,127.0.0.1:9003"
//  Output: vector of {host, port} pairs
// ─────────────────────────────────────────────
struct HostPort {
    std::string host;
    int port;
};

std::vector<HostPort> parseBackends(const std::string& str) {
    std::vector<HostPort> result;
    std::istringstream ss(str);
    std::string token;

    while (std::getline(ss, token, ',')) {
        size_t colonPos = token.rfind(':');
        if (colonPos != std::string::npos) {
            std::string host = token.substr(0, colonPos);
            int port = std::stoi(token.substr(colonPos + 1));
            result.push_back({host, port});
        }
    }

    return result;
}

// ─────────────────────────────────────────────
//  Print Banner
// ─────────────────────────────────────────────
void printBanner() {
    std::cout << "\033[1;36m" << R"(
   _____ ____  ____    __                __   ____        __
  /_  _// __/ / __ \  / /  ___  ___  ___/ /  / __ ) ___ _/ /
   / / / /__ / /_/ / / /__/ _ \/ _ \/ _  /  / __  |/ _ `/ /
  / / /\__ \/ ____/ /____/\___/\_,_/\__,_/  /_____/\__,_/_/
 /_/ /____/_/       Layer 4 TCP Load Balancer v1.0
    )" << "\033[0m\n";
}

// ─────────────────────────────────────────────
//  Main
// ─────────────────────────────────────────────
int main(int argc, char* argv[]) {
    // Default configuration
    int port = 8080;
    std::string algorithm = "rr";
    int healthInterval = 3;
    std::string backendStr = "127.0.0.1:9001,127.0.0.1:9002,127.0.0.1:9003";

    // Parse command-line arguments
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--algorithm" && i + 1 < argc) {
            algorithm = argv[++i];
        } else if (arg == "--health-interval" && i + 1 < argc) {
            healthInterval = std::stoi(argv[++i]);
        } else if (arg == "--backends" && i + 1 < argc) {
            backendStr = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            printBanner();
            std::cout << "Usage: lb.exe [options]\n\n";
            std::cout << "Options:\n";
            std::cout << "  --port <port>           Listen port (default: 8080)\n";
            std::cout << "  --algorithm <rr|lc>     Algorithm: rr (Round Robin) or lc (Least Connections)\n";
            std::cout << "  --health-interval <sec> Health check interval in seconds (default: 3)\n";
            std::cout << "  --backends <list>       Comma-separated host:port list\n";
            std::cout << "  --help                  Show this help\n\n";
            std::cout << "Example:\n";
            std::cout << "  lb.exe --port 8080 --algorithm lc --backends 127.0.0.1:9001,127.0.0.1:9002\n\n";
            return 0;
        }
    }

    printBanner();

    // Register signal handler for Ctrl+C
    signal(SIGINT, signalHandler);

    // Parse backend list
    auto backends = parseBackends(backendStr);
    if (backends.empty()) {
        std::cerr << "Error: No backends specified!\n";
        return 1;
    }

    // Create and configure the load balancer
    LoadBalancer lb(port, algorithm, healthInterval);
    g_lb = &lb;

    // Add backends to the pool
    for (auto& b : backends) {
        lb.addBackend(b.host, b.port);
    }

    // Run the load balancer (blocks until Ctrl+C)
    lb.run();

    return 0;
}
