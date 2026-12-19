#pragma once
// ============================================================
//  Live Terminal Dashboard
//  Compatible with MinGW 6.3.0 (uses Windows CreateThread)
// ============================================================

#include "backend.h"
#include "algorithms.h"
#include "health_checker.h"
#include <vector>
#include <string>
#include <chrono>

class Dashboard {
public:
    Dashboard(std::vector<Backend*>& backends,
              LBAlgorithm* algorithm,
              HealthChecker* healthChecker,
              int listenPort);
    ~Dashboard();

    void start();
    void stop();

    void incrementTotalConnections();
    void incrementActiveConnections();
    void decrementActiveConnections();
    void addBytesForwarded(long long bytes);

    int getTotalConnections() const { return (int)totalConnections_; }
    int getActiveConnections() const { return (int)currentActiveConnections_; }

private:
    static DWORD WINAPI threadFunc(LPVOID param);
    void renderLoop();
    void render();
    void clearScreen();
    std::string formatBytes(long long bytes);
    std::string formatUptime();

    std::vector<Backend*>& backends_;
    LBAlgorithm* algorithm_;
    HealthChecker* healthChecker_;
    int listenPort_;

    HANDLE thread_;
    volatile bool running_;

    volatile long totalConnections_;
    volatile long currentActiveConnections_;
    volatile long totalBytesForwarded_;

    std::chrono::steady_clock::time_point startTime_;
};
