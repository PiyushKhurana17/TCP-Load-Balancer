#pragma once
// ============================================================
//  Health Checker — Background Heartbeat Thread
//  Compatible with MinGW 6.3.0 (uses Windows CreateThread)
// ============================================================

#include "backend.h"
#include <vector>

class HealthChecker {
public:
    HealthChecker(std::vector<Backend*>& backends, int intervalSeconds = 3);
    ~HealthChecker();

    void start();
    void stop();

    int getTotalChecks() const { return (int)totalChecks_; }
    int getTotalFailures() const { return (int)totalFailures_; }

private:
    static DWORD WINAPI threadFunc(LPVOID param);
    void healthCheckLoop();
    bool probeBackend(const Backend& backend);

    std::vector<Backend*>& backends_;
    int intervalSeconds_;
    HANDLE thread_;
    volatile bool running_;
    volatile long totalChecks_;
    volatile long totalFailures_;
};
