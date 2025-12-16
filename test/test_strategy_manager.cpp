#include "StrategyManager.h"
#include "Logger.h"

#include <cassert>
#include <iostream>
#include <fstream>
#include <thread>
#include <chrono>
#include <filesystem>
#include <atomic>

namespace fs = std::filesystem;

std::atomic<int> g_callbackCount(0);

void testCallback() {
    g_callbackCount++;
    LOG_MODULE_INFO("Test", "回调被触发，计数: %d", g_callbackCount.load());
}

void createTestFile(const std::string& path, const std::string& content) {
    std::ofstream file(path);
    file << content;
    file.close();
}

void modifyTestFile(const std::string& path, const std::string& additionalContent) {
    std::ofstream file(path, std::ios::app);
    file << additionalContent;
    file.close();
}

void test_basic_initialization() {
    std::cout << "\n=== 测试1: 基本初始化 ===\n";
    
    std::string testConfig = "/tmp/test_config_basic.txt";
    createTestFile(testConfig, "# 测试配置\nkey=value\n");
    
    StrategyManager manager(testConfig);
    assert(manager.initialize() && "初始化应该成功");
    
    manager.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    manager.stop();
    
    fs::remove(testConfig);
    std::cout << "✓ 基本初始化测试通过\n";
}

void test_config_file_not_exist() {
    std::cout << "\n=== 测试2: 配置文件不存在 ===\n";
    
    std::string testConfig = "/tmp/nonexistent_config.txt";
    
    StrategyManager manager(testConfig);
    assert(!manager.initialize() && "不存在的文件应该初始化失败");
    
    std::cout << "✓ 配置文件不存在测试通过\n";
}

void test_file_modification_detection() {
    std::cout << "\n=== 测试3: 文件修改检测 ===\n";
    
    std::string testConfig = "/tmp/test_config_modify.txt";
    createTestFile(testConfig, "# 初始配置\ninitial=true\n");
    
    g_callbackCount = 0;
    
    StrategyManager manager(testConfig);
    manager.setOnConfigChangeCallback(testCallback);
    
    assert(manager.initialize() && "初始化应该成功");
    manager.start();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    LOG_MODULE_INFO("Test", "修改配置文件...");
    modifyTestFile(testConfig, "modified=true\n");
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    assert(g_callbackCount.load() > 0 && "回调应该被触发至少一次");
    LOG_MODULE_INFO("Test", "回调触发次数: %d", g_callbackCount.load());
    
    manager.stop();
    fs::remove(testConfig);
    
    std::cout << "✓ 文件修改检测测试通过\n";
}

void test_multiple_modifications() {
    std::cout << "\n=== 测试4: 多次修改 ===\n";
    
    std::string testConfig = "/tmp/test_config_multiple.txt";
    createTestFile(testConfig, "# 初始配置\n");
    
    g_callbackCount = 0;
    
    StrategyManager manager(testConfig);
    manager.setOnConfigChangeCallback(testCallback);
    
    assert(manager.initialize() && "初始化应该成功");
    manager.start();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    
    for (int i = 0; i < 3; i++) {
        LOG_MODULE_INFO("Test", "第%d次修改配置文件", i + 1);
        modifyTestFile(testConfig, "iteration=" + std::to_string(i) + "\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    LOG_MODULE_INFO("Test", "总回调触发次数: %d", g_callbackCount.load());
    assert(g_callbackCount.load() >= 3 && "回调应该被触发至少3次");
    
    manager.stop();
    fs::remove(testConfig);
    
    std::cout << "✓ 多次修改测试通过\n";
}

void test_rapid_modifications() {
    std::cout << "\n=== 测试5: 快速连续修改 ===\n";
    
    std::string testConfig = "/tmp/test_config_rapid.txt";
    createTestFile(testConfig, "# 初始配置\n");
    
    g_callbackCount = 0;
    
    StrategyManager manager(testConfig);
    manager.setOnConfigChangeCallback(testCallback);
    
    assert(manager.initialize() && "初始化应该成功");
    manager.start();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    
    LOG_MODULE_INFO("Test", "快速连续修改配置文件5次");
    for (int i = 0; i < 5; i++) {
        modifyTestFile(testConfig, "rapid=" + std::to_string(i) + "\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    
    LOG_MODULE_INFO("Test", "快速修改后回调触发次数: %d", g_callbackCount.load());
    assert(g_callbackCount.load() > 0 && "至少应该检测到一次修改");
    
    manager.stop();
    fs::remove(testConfig);
    
    std::cout << "✓ 快速连续修改测试通过\n";
}

void test_stop_responsiveness() {
    std::cout << "\n=== 测试6: stop()响应速度 ===\n";
    
    std::string testConfig = "/tmp/test_config_stop.txt";
    createTestFile(testConfig, "# 测试配置\n");
    
    StrategyManager manager(testConfig);
    assert(manager.initialize() && "初始化应该成功");
    manager.start();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    auto startTime = std::chrono::steady_clock::now();
    manager.stop();
    auto endTime = std::chrono::steady_clock::now();
    
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    LOG_MODULE_INFO("Test", "stop()响应时间: %ld ms", duration.count());
    
    assert(duration.count() < 6000 && "stop()应该在6秒内响应（5秒poll超时 + 1秒余量）");
    
    fs::remove(testConfig);
    
    std::cout << "✓ stop()响应速度测试通过\n";
}

int main() {
    std::cout << "========================================\n";
    std::cout << "  StrategyManager 单元测试套件\n";
    std::cout << "========================================\n";
    
    try {
        test_basic_initialization();
        test_config_file_not_exist();
        test_file_modification_detection();
        test_multiple_modifications();
        test_rapid_modifications();
        test_stop_responsiveness();
        
        std::cout << "\n========================================\n";
        std::cout << "  所有测试通过！✓\n";
        std::cout << "========================================\n";
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n测试失败: " << e.what() << std::endl;
        return 1;
    }
}
