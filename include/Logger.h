#pragma once

#include <iostream>
#include <string>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <ctime>

namespace Logger {

inline std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto now_time_t = std::chrono::system_clock::to_time_t(now);
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&now_time_t), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << now_ms.count();
    return ss.str();
}

template<typename... Args>
void logInfo(const std::string& module, const std::string& message, Args&&... args) {
    std::cout << "[" << getCurrentTimestamp() << "] [INFO] [" << module << "] ";
    if constexpr (sizeof...(args) == 0) {
        std::cout << message << std::endl;
    } else {
        char buffer[1024];
        snprintf(buffer, sizeof(buffer), message.c_str(), std::forward<Args>(args)...);
        std::cout << buffer << std::endl;
    }
}

template<typename... Args>
void logError(const std::string& module, const std::string& message, Args&&... args) {
    std::cerr << "[" << getCurrentTimestamp() << "] [ERROR] [" << module << "] ";
    if constexpr (sizeof...(args) == 0) {
        std::cerr << message << std::endl;
    } else {
        char buffer[1024];
        snprintf(buffer, sizeof(buffer), message.c_str(), std::forward<Args>(args)...);
        std::cerr << buffer << std::endl;
    }
}

}

#define LOG_MODULE_INFO(module, message, ...) Logger::logInfo(module, message, ##__VA_ARGS__)
#define LOG_MODULE_ERROR(module, message, ...) Logger::logError(module, message, ##__VA_ARGS__)
