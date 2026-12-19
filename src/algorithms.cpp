// ============================================================
//  Load Balancing Algorithm Implementations
//  Compatible with MinGW 6.3.0
// ============================================================

#include "algorithms.h"
#include "logger.h"
#include <climits>

// ─────────────────────────────────────────────
//  Round Robin Implementation
//
//  How it works:
//    1. Start from current index position
//    2. Cycle through all backends
//    3. Pick the first healthy one found
//    4. Advance the index for next call
//
//  Time Complexity: O(n) worst case
//  This ensures fair distribution of load
//  across all healthy backend servers.
// ─────────────────────────────────────────────
Backend* RoundRobin::selectBackend(std::vector<Backend*>& backends) {
    int n = (int)backends.size();
    if (n == 0) return NULL;

    // Try each backend starting from current index
    for (int i = 0; i < n; ++i) {
        int idx = ((int)currentIndex_ + i) % n;
        if (backends[idx]->healthy) {
            InterlockedExchange(&currentIndex_, (idx + 1) % n);
            LOG_DEBUG("Round Robin selected: " + backends[idx]->name());
            return backends[idx];
        }
    }

    LOG_WARN("Round Robin: No healthy backends available!");
    return NULL;
}

// ─────────────────────────────────────────────
//  Least Connections Implementation
//
//  How it works:
//    1. Iterate through all backends
//    2. Skip unhealthy ones
//    3. Track the one with minimum active connections
//    4. Return it
//
//  Time Complexity: O(n)
//  This ensures load-aware routing — servers
//  under heavy load receive fewer new connections.
// ─────────────────────────────────────────────
Backend* LeastConnections::selectBackend(std::vector<Backend*>& backends) {
    Backend* best = NULL;
    long minConns = LONG_MAX;

    for (size_t i = 0; i < backends.size(); ++i) {
        Backend* b = backends[i];
        if (b->healthy) {
            long conns = b->activeConnections;
            if (conns < minConns) {
                minConns = conns;
                best = b;
            }
        }
    }

    if (best) {
        LOG_DEBUG("Least Connections selected: " + best->name() +
                  " (active: " + std::to_string(minConns) + ")");
    } else {
        LOG_WARN("Least Connections: No healthy backends available!");
    }

    return best;
}

// ─────────────────────────────────────────────
//  Factory Function
// ─────────────────────────────────────────────
LBAlgorithm* createAlgorithm(const std::string& name) {
    if (name == "lc" || name == "least-connections" || name == "least_connections") {
        return new LeastConnections();
    }
    // Default to Round Robin
    return new RoundRobin();
}
