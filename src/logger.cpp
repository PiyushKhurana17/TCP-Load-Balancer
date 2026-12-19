// ============================================================
//  Thread-Safe Logger Implementation
//  Compatible with MinGW 6.3.0 (uses Windows API for threading)
// ============================================================

#include "logger.h"
#include <iostream>
#include <sstream>
#include <chrono>
#include <ctime>
#include <iomanip>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

Logger::Logger() : debugEnabled_(false), logHead_(0), logCount_(0) {
    InitializeCriticalSection(&cs_);

    // Enable ANSI color codes on Windows 10+
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    }
}

void Logger::info(const std::string& msg)    { log(LogLevel::INFO, msg); }
void Logger::warn(const std::string& msg)    { log(LogLevel::WARN, msg); }
void Logger::error(const std::string& msg)   { log(LogLevel::ERR, msg); }
void Logger::success(const std::string& msg) { log(LogLevel::SUCCESS, msg); }
void Logger::debug(const std::string& msg) {
    if (debugEnabled_) log(LogLevel::DEBUG, msg);
}

void Logger::setDebugEnabled(bool enabled) { debugEnabled_ = enabled; }

std::string Logger::getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;

    struct tm* tm_now = localtime(&time_t_now);

    std::ostringstream oss;
    oss << std::put_time(tm_now, "%H:%M:%S")
        << "." << std::setfill('0') << std::setw(3) << ms.count();
    return oss.str();
}

std::string Logger::levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:    return "INFO ";
        case LogLevel::WARN:    return "WARN ";
        case LogLevel::ERR:     return "ERROR";
        case LogLevel::SUCCESS: return " OK  ";
        case LogLevel::DEBUG:   return "DEBUG";
        default:                return "???? ";
    }
}

// ANSI color codes
int Logger::levelToColor(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:    return 36; // cyan
        case LogLevel::WARN:    return 33; // yellow
        case LogLevel::ERR:     return 31; // red
        case LogLevel::SUCCESS: return 32; // green
        case LogLevel::DEBUG:   return 90; // grey
        default:                return 37; // white
    }
}

void Logger::log(LogLevel level, const std::string& msg) {
    EnterCriticalSection(&cs_);

    std::string ts = getTimestamp();
    int color = levelToColor(level);
    std::string lvl = levelToString(level);

    // Format: [HH:MM:SS.mmm] [LEVEL] message
    std::ostringstream oss;
    oss << "\033[90m[" << ts << "]\033[0m "
        << "\033[" << color << "m[" << lvl << "]\033[0m "
        << msg;

    std::string formatted = oss.str();

    // Print to console
    std::cout << formatted << std::endl;

    // Store in circular buffer (plain text for dashboard)
    std::ostringstream plain;
    plain << "[" << ts << "] [" << lvl << "] " << msg;
    logBuffer_[logHead_] = plain.str();
    logHead_ = (logHead_ + 1) % MAX_LOG_LINES;
    if (logCount_ < MAX_LOG_LINES) logCount_++;

    LeaveCriticalSection(&cs_);
}

std::string Logger::getRecentLogs(int count) {
    EnterCriticalSection(&cs_);

    std::ostringstream oss;
    int total = count < logCount_ ? count : logCount_;
    int start = 0;

    if (logCount_ >= MAX_LOG_LINES) {
        start = (logHead_ - total + MAX_LOG_LINES) % MAX_LOG_LINES;
    } else {
        start = logCount_ - total;
        if (start < 0) start = 0;
    }

    for (int i = 0; i < total; ++i) {
        int idx = (start + i) % MAX_LOG_LINES;
        oss << logBuffer_[idx] << "\n";
    }

    LeaveCriticalSection(&cs_);
    return oss.str();
}
