#include "StrategyManager.h"
#include "Logger.h"

#include <iostream>
#include <fstream>
#include <thread>
#include <chrono>
#include <csignal>
#include <atomic>

std::atomic<bool> g_running(true);

void signalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\n接收到终止信号，正在退出...\n";
        g_running = false;
    }
}

void createTestConfig(const std::string& configPath) {
    std::ofstream configFile(configPath);
    if (configFile.is_open()) {
        configFile << "# 测试配置文件\n";
        configFile << "strategy=default\n";
        configFile << "interval=5\n";
        configFile << "enabled=true\n";
        configFile.close();
        std::cout << "创建测试配置文件: " << configPath << std::endl;
    }
}

void onConfigChanged() {
    LOG_MODULE_INFO("Application", "配置变更回调被触发！");
}

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);
    
    std::cout << "========================================\n";
    std::cout << "    StrategyManager inotify 演示程序\n";
    std::cout << "========================================\n\n";
    
    std::string configPath = "/tmp/strategy_config.txt";
    
    if (argc > 1) {
        configPath = argv[1];
    }
    
    createTestConfig(configPath);
    
    StrategyManager manager(configPath);
    
    manager.setOnConfigChangeCallback(onConfigChanged);
    
    if (!manager.initialize()) {
        LOG_MODULE_ERROR("Application", "策略管理器初始化失败");
        return 1;
    }
    
    manager.start();
    
    std::cout << "\n策略管理器正在运行...\n";
    std::cout << "提示: 您可以修改配置文件 '" << configPath << "' 来测试inotify监控\n";
    std::cout << "      例如: echo 'strategy=aggressive' >> " << configPath << "\n";
    std::cout << "      或使用编辑器: vim " << configPath << "\n";
    std::cout << "按 Ctrl+C 退出\n\n";
    
    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    manager.stop();
    
    std::cout << "\n程序已退出\n";
    
    return 0;
}
