// ============================================================
//  Live Terminal Dashboard Implementation
//  Compatible with MinGW 6.3.0
// ============================================================

#include "dashboard.h"
#include "logger.h"
#include <iomanip>
#include <iostream>
#include <sstream>

Dashboard::Dashboard(std::vector<Backend *> &backends, LBAlgorithm *algorithm,
                     HealthChecker *healthChecker, int listenPort)
    : backends_(backends), algorithm_(algorithm), healthChecker_(healthChecker),
      listenPort_(listenPort), thread_(NULL), running_(false),
      totalConnections_(0), currentActiveConnections_(0),
      totalBytesForwarded_(0), startTime_(std::chrono::steady_clock::now()) {}

Dashboard::~Dashboard() { stop(); }

DWORD WINAPI Dashboard::threadFunc(LPVOID param) {
  Dashboard *self = (Dashboard *)param;
  self->renderLoop();
  return 0;
}

void Dashboard::start() {
  running_ = true;
  thread_ = CreateThread(NULL, 0, threadFunc, this, 0, NULL);
}

void Dashboard::stop() {
  running_ = false;
  if (thread_ != NULL) {
    WaitForSingleObject(thread_, 5000);
    CloseHandle(thread_);
    thread_ = NULL;
  }
}

void Dashboard::incrementTotalConnections() {
  InterlockedIncrement(&totalConnections_);
}
void Dashboard::incrementActiveConnections() {
  InterlockedIncrement(&currentActiveConnections_);
}
void Dashboard::decrementActiveConnections() {
  InterlockedDecrement(&currentActiveConnections_);
}
void Dashboard::addBytesForwarded(long long bytes) {
  InterlockedExchangeAdd((volatile LONG *)&totalBytesForwarded_, (LONG)bytes);
}

void Dashboard::clearScreen() { std::cout << "\033[2J\033[H"; }

std::string Dashboard::formatBytes(long long bytes) {
  const char *units[] = {"B", "KB", "MB", "GB"};
  int idx = 0;
  double val = (double)bytes;
  while (val >= 1024.0 && idx < 3) {
    val /= 1024.0;
    idx++;
  }
  std::ostringstream oss;
  oss << std::fixed << std::setprecision(1) << val << " " << units[idx];
  return oss.str();
}

std::string Dashboard::formatUptime() {
  auto now = std::chrono::steady_clock::now();
  auto elapsed =
      std::chrono::duration_cast<std::chrono::seconds>(now - startTime_);
  int total = (int)elapsed.count();
  int hours = total / 3600;
  int mins = (total % 3600) / 60;
  int secs = total % 60;

  std::ostringstream oss;
  oss << std::setfill('0') << std::setw(2) << hours << ":" << std::setw(2)
      << mins << ":" << std::setw(2) << secs;
  return oss.str();
}

void Dashboard::render() {
  clearScreen();

  int healthyCount = 0;
  for (size_t i = 0; i < backends_.size(); ++i) {
    if (backends_[i]->healthy)
      healthyCount++;
  }

  std::cout << "\033[1;36m";
  std::cout << "\n";
  std::cout
      << "  +==============================================================+\n";
  std::cout << "  |            TCP LOAD BALANCER - LIVE DASHBOARD              "
               "   |\n";
  std::cout
      << "  +==============================================================+\n";
  std::cout << "\033[0m\n";

  // General Stats
  std::cout << "\033[1;33m  +--- General Stats "
               "-------------------------------------------+\033[0m\n";
  std::cout << "  |  Listen Port:       \033[1;37m" << listenPort_
            << "\033[0m\n";
  std::cout << "  |  Algorithm:         \033[1;37m" << algorithm_->name()
            << "\033[0m\n";
  std::cout << "  |  Uptime:            \033[1;37m" << formatUptime()
            << "\033[0m\n";
  std::cout << "  |  Total Connections:  \033[1;37m" << (int)totalConnections_
            << "\033[0m\n";
  std::cout << "  |  Active Connections: \033[1;37m"
            << (int)currentActiveConnections_ << "\033[0m\n";
  std::cout << "  |  Bytes Forwarded:    \033[1;37m"
            << formatBytes((long long)totalBytesForwarded_) << "\033[0m\n";
  std::cout << "  |  Health Checks:      \033[1;37m"
            << healthChecker_->getTotalChecks()
            << " (failures: " << healthChecker_->getTotalFailures()
            << ")\033[0m\n";
  std::cout << "\033[1;33m  "
               "+-------------------------------------------------------------+"
               "\033[0m\n\n";

  // Backend Status Table
  std::cout << "\033[1;35m  +--- Backend Pool (" << healthyCount << "/"
            << backends_.size()
            << " healthy) ----------------------------+\033[0m\n";
  std::cout << "  |  " << std::left << std::setw(22) << "SERVER"
            << std::setw(14) << "STATUS"
            << "CONNECTIONS   |\n";
  std::cout << "  |  " << std::string(47, '-') << " |\n";

  for (size_t i = 0; i < backends_.size(); ++i) {
    Backend *b = backends_[i];
    bool healthy = b->healthy;
    int conns = (int)b->activeConnections;

    std::string status;
    if (healthy) {
      status = "\033[1;32m[HEALTHY] \033[0m";
    } else {
      status = "\033[1;31m[ DOWN  ] \033[0m";
    }

    // Connection bar visualization
    std::string connBar = "";
    int barLen = conns < 10 ? conns : 10;
    for (int j = 0; j < barLen; ++j)
      connBar += "#";
    for (int j = barLen; j < 10; ++j)
      connBar += ".";

    std::cout << "  |  " << std::left << std::setw(22) << b->name() << status
              << " " << std::setw(3) << conns << " " << connBar << " |\n";
  }

  std::cout << "\033[1;35m  "
               "+-------------------------------------------------------------+"
               "\033[0m\n\n";

  // Recent Logs
  std::cout << "\033[1;90m  +--- Recent Activity "
               "------------------------------------------+\033[0m\n";
  std::string logs = Logger::instance().getRecentLogs(18);
  std::istringstream logStream(logs);
  std::string line;
  while (std::getline(logStream, line)) {
    if (!line.empty()) {
      std::cout << "  |  " << line << "\n";
    }
  }
  std::cout << "\033[1;90m  "
               "+-------------------------------------------------------------+"
               "\033[0m\n";

  std::cout << "\n  \033[90mPress Ctrl+C to stop the load balancer\033[0m\n";
}

void Dashboard::renderLoop() {
  while (running_) {
    render();
    // Refresh every 2 seconds
    for (int i = 0; i < 4; ++i) {
      if (!running_)
        break;
      Sleep(500);
    }
  }
}
