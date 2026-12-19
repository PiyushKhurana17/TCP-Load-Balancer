// ============================================================
//  TCP Load Balancer — Core Engine Implementation
//  Compatible with MinGW 6.3.0
//
//  This file implements the complete lifecycle of a Layer 4
//  TCP load balancer:
//
//  1. INITIALIZATION:
//     - Initialize Winsock2 (Windows socket API)
//     - Create listening socket
//     - Bind to specified port
//     - Start listening for connections
//
//  2. ACCEPT LOOP:
//     - Accept incoming TCP connections from clients
//     - Spawn a new thread for each connection using CreateThread
//
//  3. CONNECTION HANDLING:
//     - Use LB algorithm to select a backend
//     - Open TCP connection to the backend
//     - Start bidirectional data relay
//
//  4. DATA RELAY:
//     - Use select() to monitor both sockets
//     - Forward data from client -> backend
//     - Forward data from backend -> client
//     - Detect disconnection from either side
//
//  5. CLEANUP:
//     - Close both sockets
//     - Update backend connection count
//     - Log the disconnection
// ============================================================

#include "load_balancer.h"
#include "logger.h"

#include <ws2tcpip.h>
#include <sstream>

// Buffer size for data relay (8 KB)
static const int RELAY_BUFFER_SIZE = 8192;

LoadBalancer::LoadBalancer(int port, const std::string& algorithmName,
                           int healthCheckInterval)
    : listenPort_(port), algorithmName_(algorithmName),
      healthCheckInterval_(healthCheckInterval),
      algorithm_(NULL), healthChecker_(NULL), dashboard_(NULL),
      listenSocket_(INVALID_SOCKET), running_(false) {

    algorithm_ = createAlgorithm(algorithmName);
}

LoadBalancer::~LoadBalancer() {
    stop();

    delete dashboard_;
    delete healthChecker_;
    delete algorithm_;

    for (size_t i = 0; i < backends_.size(); ++i) {
        delete backends_[i];
    }
    backends_.clear();
}

// ─────────────────────────────────────────────
//  Add a backend to the pool
// ─────────────────────────────────────────────
void LoadBalancer::addBackend(const std::string& host, int port) {
    backends_.push_back(new Backend(host, port));
    LOG_INFO("Added backend: " + host + ":" + std::to_string(port));
}

// ─────────────────────────────────────────────
//  Initialize Winsock2
// ─────────────────────────────────────────────
bool LoadBalancer::initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        LOG_ERROR("WSAStartup failed with error: " + std::to_string(result));
        return false;
    }
    LOG_SUCCESS("Winsock 2.2 initialized");
    return true;
}

// ─────────────────────────────────────────────
//  Create Listening Socket
// ─────────────────────────────────────────────
bool LoadBalancer::createListenSocket() {
    listenSocket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket_ == INVALID_SOCKET) {
        LOG_ERROR("Failed to create listen socket: " +
                  std::to_string(WSAGetLastError()));
        return false;
    }

    int opt = 1;
    setsockopt(listenSocket_, SOL_SOCKET, SO_REUSEADDR,
               (const char*)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(listenPort_);

    if (bind(listenSocket_, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        LOG_ERROR("Bind failed on port " + std::to_string(listenPort_) +
                  ": " + std::to_string(WSAGetLastError()));
        closesocket(listenSocket_);
        return false;
    }

    if (listen(listenSocket_, 128) == SOCKET_ERROR) {
        LOG_ERROR("Listen failed: " + std::to_string(WSAGetLastError()));
        closesocket(listenSocket_);
        return false;
    }

    LOG_SUCCESS("Listening on port " + std::to_string(listenPort_));
    return true;
}

// ─────────────────────────────────────────────
//  Connect to a Backend Server
// ─────────────────────────────────────────────
SOCKET LoadBalancer::connectToBackend(Backend* backend) {
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(backend->port);
    addr.sin_addr.s_addr = inet_addr(backend->host.c_str());

    // Set a connect timeout using non-blocking + select
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);

    int result = connect(sock, (struct sockaddr*)&addr, sizeof(addr));

    if (result != 0) {
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK) {
            fd_set writefds;
            FD_ZERO(&writefds);
            FD_SET(sock, &writefds);

            struct timeval timeout;
            timeout.tv_sec = 3;
            timeout.tv_usec = 0;

            int sel = select(0, NULL, &writefds, NULL, &timeout);
            if (sel <= 0 || !FD_ISSET(sock, &writefds)) {
                closesocket(sock);
                return INVALID_SOCKET;
            }

            int optval = 0;
            int optlen = sizeof(optval);
            getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&optval, &optlen);
            if (optval != 0) {
                closesocket(sock);
                return INVALID_SOCKET;
            }
        } else {
            closesocket(sock);
            return INVALID_SOCKET;
        }
    }

    // Switch back to blocking mode for data transfer
    mode = 0;
    ioctlsocket(sock, FIONBIO, &mode);

    return sock;
}

// ─────────────────────────────────────────────
//  Bidirectional Data Relay
// ─────────────────────────────────────────────
void LoadBalancer::relayData(SOCKET clientSocket, SOCKET backendSocket,
                              Backend* backend, const std::string& clientAddr) {
    char buffer[RELAY_BUFFER_SIZE];

    while (running_) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(clientSocket, &readfds);
        FD_SET(backendSocket, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int activity = select(0, &readfds, NULL, NULL, &timeout);

        if (activity < 0) break;
        if (activity == 0) continue;

        // Data from CLIENT -> forward to BACKEND
        if (FD_ISSET(clientSocket, &readfds)) {
            int bytesRead = recv(clientSocket, buffer, RELAY_BUFFER_SIZE, 0);
            if (bytesRead <= 0) {
                LOG_INFO("Client " + clientAddr + " disconnected");
                break;
            }
            int totalSent = 0;
            while (totalSent < bytesRead) {
                int sent = send(backendSocket, buffer + totalSent,
                                bytesRead - totalSent, 0);
                if (sent <= 0) break;
                totalSent += sent;
            }
            if (totalSent < bytesRead) break;
            if (dashboard_) dashboard_->addBytesForwarded(bytesRead);
        }

        // Data from BACKEND -> forward to CLIENT
        if (FD_ISSET(backendSocket, &readfds)) {
            int bytesRead = recv(backendSocket, buffer, RELAY_BUFFER_SIZE, 0);
            if (bytesRead <= 0) {
                LOG_INFO("Backend " + backend->name() +
                          " closed connection for " + clientAddr);
                break;
            }
            int totalSent = 0;
            while (totalSent < bytesRead) {
                int sent = send(clientSocket, buffer + totalSent,
                                bytesRead - totalSent, 0);
                if (sent <= 0) break;
                totalSent += sent;
            }
            if (totalSent < bytesRead) break;
            if (dashboard_) dashboard_->addBytesForwarded(bytesRead);
        }
    }
}

// ─────────────────────────────────────────────
//  Handle a Single Client Connection
// ─────────────────────────────────────────────
void LoadBalancer::handleClient(SOCKET clientSocket, const std::string& clientAddr) {
    Backend* backend = NULL;
    SOCKET backendSocket = INVALID_SOCKET;
    size_t maxAttempts = backends_.size();

    // Try connecting to a backend; if connection fails, mark it UNHEALTHY and failover immediately
    for (size_t attempt = 0; attempt < maxAttempts; ++attempt) {
        backend = algorithm_->selectBackend(backends_);
        if (!backend) {
            break;
        }

        LOG_INFO("Routing " + clientAddr + " -> " + backend->name());

        backendSocket = connectToBackend(backend);
        if (backendSocket != INVALID_SOCKET) {
            break; // Connection succeeded!
        }

        // Connection failed: mark backend unhealthy (passive health check / circuit breaking)
        backend->healthy = false;
        LOG_WARN("Connection failed to " + backend->name() + " - marked UNHEALTHY, failing over to next backend...");
    }

    if (backendSocket == INVALID_SOCKET || !backend) {
        LOG_ERROR("No available backends could serve client " + clientAddr);
        const char* errMsg = "ERROR: No healthy backends available\r\n";
        send(clientSocket, errMsg, (int)strlen(errMsg), 0);
        closesocket(clientSocket);
        if (dashboard_) dashboard_->decrementActiveConnections();
        return;
    }

    InterlockedIncrement(&backend->activeConnections);
    LOG_SUCCESS("Connected: " + clientAddr + " <-> " + backend->name());

    relayData(clientSocket, backendSocket, backend, clientAddr);

    InterlockedDecrement(&backend->activeConnections);
    closesocket(clientSocket);
    closesocket(backendSocket);
    if (dashboard_) dashboard_->decrementActiveConnections();

    LOG_INFO("Connection closed: " + clientAddr + " <-> " + backend->name());
}

DWORD WINAPI LoadBalancer::clientThreadRoutine(LPVOID param) {
    ClientContext* ctx = (ClientContext*)param;
    if (ctx && ctx->lb) {
        ctx->lb->handleClient(ctx->clientSocket, ctx->clientAddr);
    }
    delete ctx;
    return 0;
}

// ─────────────────────────────────────────────
//  Accept Loop
// ─────────────────────────────────────────────
void LoadBalancer::acceptLoop() {
    while (running_) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(listenSocket_, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int activity = select(0, &readfds, NULL, NULL, &timeout);
        if (activity <= 0) continue;

        struct sockaddr_in clientAddr;
        int addrLen = sizeof(clientAddr);
        SOCKET clientSocket = accept(listenSocket_,
                                     (struct sockaddr*)&clientAddr, &addrLen);

        if (clientSocket == INVALID_SOCKET) {
            if (running_) {
                LOG_ERROR("Accept failed: " + std::to_string(WSAGetLastError()));
            }
            continue;
        }

        char* ipStr = inet_ntoa(clientAddr.sin_addr);
        std::string clientAddrStr = (ipStr ? std::string(ipStr) : "unknown") + ":" +
                                    std::to_string(ntohs(clientAddr.sin_port));

        LOG_INFO("New connection from " + clientAddrStr);
        if (dashboard_) {
            dashboard_->incrementTotalConnections();
            dashboard_->incrementActiveConnections();
        }

        ClientContext* ctx = new ClientContext();
        ctx->lb = this;
        ctx->clientSocket = clientSocket;
        ctx->clientAddr = clientAddrStr;

        HANDLE hThread = CreateThread(NULL, 0, clientThreadRoutine, ctx, 0, NULL);
        if (hThread != NULL) {
            CloseHandle(hThread); // Thread continues running detached
        } else {
            LOG_ERROR("Failed to spawn worker thread for client");
            delete ctx;
            closesocket(clientSocket);
            if (dashboard_) dashboard_->decrementActiveConnections();
        }
    }
}

// ─────────────────────────────────────────────
//  Run the Load Balancer (Main Entry Point)
// ─────────────────────────────────────────────
void LoadBalancer::run() {
    LOG_INFO("=== TCP Load Balancer Starting ===");
    LOG_INFO("Algorithm: " + algorithm_->name());
    LOG_INFO("Port: " + std::to_string(listenPort_));
    LOG_INFO("Backends: " + std::to_string(backends_.size()));

    if (!initWinsock()) return;

    if (!createListenSocket()) {
        WSACleanup();
        return;
    }

    running_ = true;

    healthChecker_ = new HealthChecker(backends_, healthCheckInterval_);
    healthChecker_->start();

    dashboard_ = new Dashboard(backends_, algorithm_, healthChecker_, listenPort_);
    dashboard_->start();

    LOG_SUCCESS("Load Balancer is READY - accepting connections");

    acceptLoop();

    LOG_INFO("Shutting down...");
    if (dashboard_) dashboard_->stop();
    if (healthChecker_) healthChecker_->stop();
    closesocket(listenSocket_);
    WSACleanup();
    LOG_INFO("Load Balancer stopped.");
}

// ─────────────────────────────────────────────
//  Stop the Load Balancer
// ─────────────────────────────────────────────
void LoadBalancer::stop() {
    running_ = false;
}
