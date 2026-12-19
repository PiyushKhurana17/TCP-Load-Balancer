#pragma once
// ============================================================
//  Load Balancing Algorithms
//  - Round Robin: Cycles through healthy backends sequentially
//  - Least Connections: Picks backend with fewest active conns
//  Compatible with MinGW 6.3.0
// ============================================================

#include "backend.h"
#include <vector>
#include <string>

// Abstract base class for load balancing strategy
class LBAlgorithm {
public:
    virtual ~LBAlgorithm() {}

    // Select the next backend to forward a connection to.
    // Returns NULL if no healthy backend is available.
    virtual Backend* selectBackend(std::vector<Backend*>& backends) = 0;

    // Human-readable name for display
    virtual std::string name() const = 0;
};

// ─────────────────────────────────────────────
//  Round Robin Algorithm
//  Distributes connections evenly by cycling
//  through the list of healthy backends.
// ─────────────────────────────────────────────
class RoundRobin : public LBAlgorithm {
public:
    RoundRobin() : currentIndex_(0) {}
    Backend* selectBackend(std::vector<Backend*>& backends);
    std::string name() const { return "Round Robin"; }

private:
    volatile long currentIndex_;
};

// ─────────────────────────────────────────────
//  Least Connections Algorithm
//  Routes new connections to the backend with
//  the fewest currently active connections.
// ─────────────────────────────────────────────
class LeastConnections : public LBAlgorithm {
public:
    Backend* selectBackend(std::vector<Backend*>& backends);
    std::string name() const { return "Least Connections"; }
};

// Factory function to create algorithm by name
LBAlgorithm* createAlgorithm(const std::string& name);
