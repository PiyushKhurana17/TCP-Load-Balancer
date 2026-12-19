#pragma once
// ============================================================
//  Thread-Safe Logger
//  Provides timestamped, color-coded logging with log levels
//  Compatible with MinGW 6.3.0 (uses Windows threading)
// ============================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

enum class LogLevel {
    INFO,
    WARN,
    ERR,
    SUCCESS,
    DEBUG
};

class Logger {
public:
    static Logger& instance();

    void info(const std::string& msg);
    void warn(const std::string& msg);
    void error(const std::string& msg);
    void success(const std::string& msg);
    void debug(const std::string& msg);

    // Get recent log lines for dashboard display
    std::string getRecentLogs(int count = 10);

    void setDebugEnabled(bool enabled);

private:
    Logger();
    void log(LogLevel level, const std::string& msg);
    std::string getTimestamp();
    std::string levelToString(LogLevel level);
    int levelToColor(LogLevel level);

    CRITICAL_SECTION cs_;
    bool debugEnabled_;

    // Circular buffer of recent log messages (for dashboard)
    static const int MAX_LOG_LINES = 50;
    std::string logBuffer_[MAX_LOG_LINES];
    int logHead_;
    int logCount_;
};

// Convenience macros
#define LOG_INFO(msg)    Logger::instance().info(msg)
#define LOG_WARN(msg)    Logger::instance().warn(msg)
#define LOG_ERROR(msg)   Logger::instance().error(msg)
#define LOG_SUCCESS(msg) Logger::instance().success(msg)
#define LOG_DEBUG(msg)   Logger::instance().debug(msg)
