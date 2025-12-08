#pragma once

#include <string>
#include <unordered_map>
#include <memory>
#include <signal.h>
#include <atomic>
#include <iostream>
#include <thread>
#include <sched.h>
#include <chrono>
#include <ctime>

// Global shutdown flag
std::atomic<bool> g_shutdown(false);

// Signal handler for graceful shutdown
void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        std::cout << "\n[Signal] Received shutdown signal " << sig << std::endl;
        g_shutdown = true;
    }
}

// Configuration structure
struct ReceiverConfig {
    bool enable_l1 = false;
    bool enable_l2 = false;
    std::string config_file;
    int cpu_core = -1;
    std::string log_file;
    
    bool load_from_file(const std::string& file) {
        config_file = file;
        return true;
    }
};

// Contract mapping structure
struct ContractMapping {
    std::string symbol;
    int contract_id;
    std::string exchange;
};

// Shared memory handler
class SharedMemory {
private:
    std::unordered_map<std::string, std::shared_ptr<void>> storage;
    
public:
    SharedMemory() = default;
    
    template<typename T>
    void set(const std::string& key, std::shared_ptr<T> value) {
        storage[key] = value;
    }
    
    template<typename T>
    std::shared_ptr<T> get(const std::string& key) {
        auto it = storage.find(key);
        if (it != storage.end()) {
            return std::static_pointer_cast<T>(it->second);
        }
        return nullptr;
    }
    
    bool exists(const std::string& key) const {
        return storage.find(key) != storage.end();
    }
};

// Utils class
class Utils {
public:
    static bool bind_to_cpu_core(int core) {
        if (core < 0) {
            return true;
        }
        
#ifdef __linux__
        cpu_set_t cpu_set;
        CPU_ZERO(&cpu_set);
        CPU_SET(core, &cpu_set);
        
        if (sched_setaffinity(0, sizeof(cpu_set), &cpu_set) == -1) {
            std::cerr << "[Error] Failed to bind to CPU core " << core << std::endl;
            return false;
        }
        std::cout << "[Info] Successfully bound to CPU core " << core << std::endl;
        return true;
#else
        std::cout << "[Warning] CPU binding not supported on this platform" << std::endl;
        return true;
#endif
    }
    
    static std::string get_timestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        char buf[100];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&time));
        return std::string(buf);
    }
    
    static void log_message(const std::string& level, const std::string& message) {
        std::cout << "[" << get_timestamp() << "] [" << level << "] " << message << std::endl;
    }
};

// Base receiver class
class ReceiverBase {
protected:
    ReceiverConfig config;
    SharedMemory shared_memory;
    std::unordered_map<std::string, ContractMapping> contracts;
    
public:
    ReceiverBase(const ReceiverConfig& cfg) : config(cfg) {}
    
    virtual ~ReceiverBase() = default;
    
    bool initialize() {
        signal(SIGINT, signal_handler);
        signal(SIGTERM, signal_handler);
        
        if (!Utils::bind_to_cpu_core(config.cpu_core)) {
            Utils::log_message("Error", "Failed to bind to CPU core");
            return false;
        }
        
        if (!load_contract_mappings()) {
            Utils::log_message("Error", "Failed to load contract mappings");
            return false;
        }
        
        return true;
    }
    
    virtual bool load_contract_mappings() {
        Utils::log_message("Info", "Contract mappings loaded");
        return true;
    }
    
    virtual void run() = 0;
    
    virtual void shutdown() {
        Utils::log_message("Info", "Receiver shutting down gracefully");
    }
};
