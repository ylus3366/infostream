/*
 * logger.h — 简易日志工具
 */

#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace infostream {

enum class LogLevel { INFO, WARN, ERROR };

inline const char* log_level_str(LogLevel lv) noexcept {
    switch (lv) {
        case LogLevel::INFO:  return "INFO ";
        case LogLevel::WARN:  return "WARN ";
        case LogLevel::ERROR: return "ERROR";
    }
    return "????";
}

inline void log(LogLevel lv, const std::string& msg) {
    auto now  = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto tm   = *std::localtime(&time);

    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S")
        << " [" << log_level_str(lv) << "] " << msg << '\n';
    std::cerr << oss.str();
}

#define LOG_INFO(msg)  infostream::log(infostream::LogLevel::INFO,  msg)
#define LOG_WARN(msg)  infostream::log(infostream::LogLevel::WARN,  msg)
#define LOG_ERROR(msg) infostream::log(infostream::LogLevel::ERROR, msg)

}  // namespace infostream
