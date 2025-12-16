#pragma once

#include <string>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>

class StrategyManager {
public:
    StrategyManager(const std::string& configFilePath, int checkIntervalSeconds = 5);
    ~StrategyManager();

    bool initialize();
    void start();
    void stop();
    
    void setOnConfigChangeCallback(std::function<void()> callback);

private:
    bool loadConfig();
    void monitoringThread();

    std::string m_configFilePath;
    int m_checkIntervalSeconds;
    
    int m_inotifyFd;
    int m_configWatchDesc;
    
    std::atomic<bool> m_isRunning;
    std::atomic<bool> m_isMonitoring;
    
    std::thread m_monitorThread;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    
    std::function<void()> m_onConfigChangeCallback;
};
