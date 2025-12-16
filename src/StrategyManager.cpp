#include "StrategyManager.h"
#include "Logger.h"

#include <sys/inotify.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

StrategyManager::StrategyManager(const std::string& configFilePath, int checkIntervalSeconds)
    : m_configFilePath(configFilePath)
    , m_checkIntervalSeconds(checkIntervalSeconds)
    , m_inotifyFd(-1)
    , m_configWatchDesc(-1)
    , m_isRunning(false)
    , m_isMonitoring(false)
{
}

StrategyManager::~StrategyManager() {
    stop();
}

bool StrategyManager::initialize() {
    LOG_MODULE_INFO("StrategyManager", "初始化策略管理器，配置文件: %s", m_configFilePath.c_str());
    
    if (!fs::exists(m_configFilePath)) {
        LOG_MODULE_ERROR("StrategyManager", "配置文件不存在: %s", m_configFilePath.c_str());
        return false;
    }
    
    if (!loadConfig()) {
        LOG_MODULE_ERROR("StrategyManager", "加载配置文件失败");
        return false;
    }
    
    m_inotifyFd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (m_inotifyFd < 0) {
        LOG_MODULE_ERROR("StrategyManager", "inotify初始化失败: %s", strerror(errno));
        return false;
    }
    
    m_configWatchDesc = inotify_add_watch(m_inotifyFd, m_configFilePath.c_str(), 
                                          IN_MODIFY | IN_CLOSE_WRITE);
    if (m_configWatchDesc < 0) {
        LOG_MODULE_ERROR("StrategyManager", "添加inotify监视失败: %s, 错误: %s", 
                        m_configFilePath.c_str(), strerror(errno));
        close(m_inotifyFd);
        m_inotifyFd = -1;
        return false;
    }
    
    LOG_MODULE_INFO("StrategyManager", "inotify监控初始化成功 (fd=%d, wd=%d)", 
                   m_inotifyFd, m_configWatchDesc);
    
    return true;
}

void StrategyManager::start() {
    if (m_isRunning.load()) {
        LOG_MODULE_INFO("StrategyManager", "策略管理器已经在运行中");
        return;
    }
    
    LOG_MODULE_INFO("StrategyManager", "启动策略管理器...");
    m_isRunning = true;
    m_isMonitoring = true;
    m_monitorThread = std::thread(&StrategyManager::monitoringThread, this);
    LOG_MODULE_INFO("StrategyManager", "策略管理器已启动");
}

void StrategyManager::stop() {
    if (!m_isRunning.load()) {
        return;
    }
    
    LOG_MODULE_INFO("StrategyManager", "正在停止策略管理器...");
    m_isRunning = false;
    m_isMonitoring = false;
    m_cv.notify_one();
    
    if (m_configWatchDesc >= 0 && m_inotifyFd >= 0) {
        inotify_rm_watch(m_inotifyFd, m_configWatchDesc);
        m_configWatchDesc = -1;
    }
    
    if (m_inotifyFd >= 0) {
        close(m_inotifyFd);
        m_inotifyFd = -1;
    }
    
    if (m_monitorThread.joinable()) {
        m_monitorThread.join();
    }
    
    LOG_MODULE_INFO("StrategyManager", "策略管理器已停止");
}

void StrategyManager::setOnConfigChangeCallback(std::function<void()> callback) {
    m_onConfigChangeCallback = callback;
}

bool StrategyManager::loadConfig() {
    LOG_MODULE_INFO("StrategyManager", "加载配置文件: %s", m_configFilePath.c_str());
    
    std::ifstream configFile(m_configFilePath);
    if (!configFile.is_open()) {
        LOG_MODULE_ERROR("StrategyManager", "无法打开配置文件: %s", m_configFilePath.c_str());
        return false;
    }
    
    std::string line;
    while (std::getline(configFile, line)) {
        if (!line.empty() && line[0] != '#') {
            LOG_MODULE_INFO("StrategyManager", "配置项: %s", line.c_str());
        }
    }
    
    configFile.close();
    LOG_MODULE_INFO("StrategyManager", "配置文件加载成功");
    
    return true;
}

void StrategyManager::monitoringThread() {
    if (m_inotifyFd < 0) {
        LOG_MODULE_ERROR("StrategyManager", "inotify fd无效，监控线程退出");
        return;
    }
    
    LOG_MODULE_INFO("StrategyManager", "配置监控线程已启动");
    
    char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
    
    while (m_isRunning.load()) {
        struct pollfd fds[1];
        fds[0].fd = m_inotifyFd;
        fds[0].events = POLLIN;
        
        int pollRet = poll(fds, 1, 5000);
        
        if (!m_isRunning.load()) {
            break;
        }
        
        if (pollRet < 0) {
            if (errno != EINTR) {
                LOG_MODULE_ERROR("StrategyManager", "poll监听inotify fd失败: %s", strerror(errno));
                break;
            }
            continue;
        }
        
        if (pollRet == 0) {
            continue;
        }
        
        if (!(fds[0].revents & POLLIN)) {
            continue;
        }
        
        ssize_t readLen = read(m_inotifyFd, buf, sizeof(buf));
        if (readLen <= 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                LOG_MODULE_ERROR("StrategyManager", "读取inotify事件失败: %s", strerror(errno));
            }
            continue;
        }
        
        for (const char* p = buf; p < buf + readLen; ) {
            const struct inotify_event* event = (const struct inotify_event*) p;
            
            if (event->wd == m_configWatchDesc) {
                if (event->mask & (IN_MODIFY | IN_CLOSE_WRITE)) {
                    LOG_MODULE_INFO("StrategyManager", "检测到配置文件修改事件: mask=0x%x", event->mask);
                    
                    if (loadConfig()) {
                        LOG_MODULE_INFO("StrategyManager", "策略配置重新加载成功");
                        
                        if (m_onConfigChangeCallback) {
                            m_onConfigChangeCallback();
                        }
                    } else {
                        LOG_MODULE_ERROR("StrategyManager", "重新加载策略配置失败，继续使用旧配置");
                    }
                }
            }
            
            p += sizeof(struct inotify_event) + event->len;
        }
    }
    
    LOG_MODULE_INFO("StrategyManager", "监控线程退出");
}
