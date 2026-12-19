// ============================================================
//  Health Checker Implementation
//  Compatible with MinGW 6.3.0 (uses Windows API threading)
//
//  The health check mechanism works as follows:
//
//  1. A background thread wakes up every N seconds
//  2. For each backend server in the pool:
//     a. Create a new TCP socket
//     b. Set a short timeout (2 seconds)
//     c. Attempt to connect() to the backend
//     d. If connect() succeeds → mark backend as HEALTHY
//     e. If connect() fails   → mark backend as UNHEALTHY
//     f. Close the probe socket
//  3. Log any state transitions (healthy→unhealthy or vice versa)
//  4. Sleep until next interval
//
//  This is a "TCP health check" — the simplest form of
//  health probing that verifies the backend is accepting
//  TCP connections. More advanced checks could send HTTP
//  requests and verify response codes (Layer 7 health checks).
// ============================================================

#include "health_checker.h"
#include "logger.h"

#include <winsock2.h>
#include <ws2tcpip.h>

HealthChecker::HealthChecker(std::vector<Backend*>& backends, int intervalSeconds)
    : backends_(backends), intervalSeconds_(intervalSeconds),
      thread_(NULL), running_(false), totalChecks_(0), totalFailures_(0) {}

HealthChecker::~HealthChecker() {
    stop();
}

DWORD WINAPI HealthChecker::threadFunc(LPVOID param) {
    HealthChecker* self = (HealthChecker*)param;
    self->healthCheckLoop();
    return 0;
}

void HealthChecker::start() {
    running_ = true;
    thread_ = CreateThread(NULL, 0, threadFunc, this, 0, NULL);
    LOG_INFO("Health checker started (interval: " +
             std::to_string(intervalSeconds_) + "s)");
}

void HealthChecker::stop() {
    running_ = false;
    if (thread_ != NULL) {
        WaitForSingleObject(thread_, 5000);
        CloseHandle(thread_);
        thread_ = NULL;
    }
    LOG_INFO("Health checker stopped");
}

// ─────────────────────────────────────────────
//  TCP Probe — Core Health Check Logic
//
//  This function creates a TCP socket and attempts
//  to establish a connection to the backend server.
//  A successful 3-way handshake (SYN → SYN-ACK → ACK)
//  indicates the backend is alive and accepting
//  connections.
//
//  We use a 2-second connect timeout to avoid blocking
//  the health check thread for too long on unresponsive
//  backends.
// ─────────────────────────────────────────────
bool HealthChecker::probeBackend(const Backend& backend) {
    // Step 1: Create a TCP socket (AF_INET = IPv4, SOCK_STREAM = TCP)
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        return false;
    }

    // Step 2: Set non-blocking mode for timeout control
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);

    // Step 3: Prepare the destination address (backend server)
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(backend.port);
    // Use inet_addr for compatibility (IPv4 only, fine for localhost)
    addr.sin_addr.s_addr = inet_addr(backend.host.c_str());

    // Step 4: Attempt TCP connect (initiates 3-way handshake)
    int result = connect(sock, (struct sockaddr*)&addr, sizeof(addr));

    bool connected = false;

    if (result == 0) {
        connected = true;
    } else {
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK) {
            fd_set writefds;
            FD_ZERO(&writefds);
            FD_SET(sock, &writefds);

            struct timeval timeout;
            timeout.tv_sec = 2;
            timeout.tv_usec = 0;

            int sel = select(0, NULL, &writefds, NULL, &timeout);
            if (sel > 0 && FD_ISSET(sock, &writefds)) {
                int optval = 0;
                int optlen = sizeof(optval);
                getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&optval, &optlen);
                connected = (optval == 0);
            }
        }
    }

    // Step 5: Close the probe socket
    closesocket(sock);
    return connected;
}

// ─────────────────────────────────────────────
//  Main Health Check Loop
//  Runs continuously in a background thread
// ─────────────────────────────────────────────
void HealthChecker::healthCheckLoop() {
    while (running_) {
        for (size_t i = 0; i < backends_.size(); ++i) {
            if (!running_) break;

            Backend* backend = backends_[i];
            InterlockedIncrement(&totalChecks_);
            bool reachable = probeBackend(*backend);
            bool wasHealthy = backend->healthy;

            if (reachable && !wasHealthy) {
                backend->healthy = true;
                LOG_SUCCESS("Backend " + backend->name() +
                            " is now HEALTHY (re-added to pool)");
            } else if (!reachable && wasHealthy) {
                backend->healthy = false;
                InterlockedIncrement(&totalFailures_);
                LOG_ERROR("Backend " + backend->name() +
                          " is now UNHEALTHY (removed from pool)");
            } else if (!reachable) {
                InterlockedIncrement(&totalFailures_);
            }
        }

        // Sleep for the configured interval, checking running_ flag
        for (int i = 0; i < intervalSeconds_ * 2; ++i) {
            if (!running_) break;
            Sleep(500);
        }
    }
}
