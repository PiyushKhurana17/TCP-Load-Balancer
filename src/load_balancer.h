#pragma once
// ============================================================
//  TCP Load Balancer — Core Engine
//
//  This is the main component that:
//  1. Creates a listening TCP socket (server socket)
//  2. Accepts incoming client connections
//  3. Uses the selected LB algorithm to pick a backend
//  4. Opens a new TCP connection to the chosen backend
//  5. Relays data bidirectionally between client <-> backend
//  6. Manages connection lifecycle and cleanup
//
//  Compatible with MinGW 6.3.0 (Win32 threading API)
// ============================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>

#include "backend.h"
#include "algorithms.h"
#include "health_checker.h"
#include "dashboard.h"
#include <vector>
#include <string>

class LoadBalancer {
public:
    LoadBalancer(int port, const std::string& algorithmName,
                 int healthCheckInterval);
    ~LoadBalancer();

    // Add a backend server to the pool
    void addBackend(const std::string& host, int port);

    // Start the load balancer (blocks until stopped)
    void run();

    // Stop the load balancer gracefully
    void stop();

    // Context for client worker thread
    struct ClientContext {
        LoadBalancer* lb;
        SOCKET clientSocket;
        std::string clientAddr;
    };

    // Worker thread function
    static DWORD WINAPI clientThreadRoutine(LPVOID param);

private:
    // Initialize Winsock2 library
    bool initWinsock();

    // Create and bind the listening socket
    bool createListenSocket();

    // Accept loop — runs in main thread
    void acceptLoop();

    // Handle a single client connection
    void handleClient(SOCKET clientSocket, const std::string& clientAddr);

    // Connect to a backend server, returns socket or INVALID_SOCKET
    SOCKET connectToBackend(Backend* backend);

    // Relay data bidirectionally between client and backend
    void relayData(SOCKET clientSocket, SOCKET backendSocket,
                   Backend* backend, const std::string& clientAddr);

    // Configuration
    int listenPort_;
    std::string algorithmName_;
    int healthCheckInterval_;

    // Backend pool
    std::vector<Backend*> backends_;

    // Components
    LBAlgorithm* algorithm_;
    HealthChecker* healthChecker_;
    Dashboard* dashboard_;

    // Socket
    SOCKET listenSocket_;

    // State
    volatile bool running_;
};
