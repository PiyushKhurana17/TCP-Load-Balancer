#pragma once
// ============================================================
//  Backend Server Representation
//  Tracks health status, active connections, and address info
//  Compatible with MinGW 6.3.0 (uses volatile + CS instead of atomic)
// ============================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

struct Backend {
    std::string host;
    int         port;

    // Health state — updated by health checker thread
    volatile bool healthy;

    // Active connections — updated by forwarding threads
    volatile long activeConnections;

    // Display name for logging
    std::string name() const {
        return host + ":" + std::to_string(port);
    }

    Backend(const std::string& h, int p)
        : host(h), port(p), healthy(true), activeConnections(0) {}

    Backend(const Backend& other)
        : host(other.host), port(other.port),
          healthy(other.healthy),
          activeConnections(other.activeConnections) {}

    Backend& operator=(const Backend&) = delete;
};
