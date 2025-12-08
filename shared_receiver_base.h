#ifndef SHARED_RECEIVER_BASE_H
#define SHARED_RECEIVER_BASE_H

#include <iostream>
#include <string>
#include <memory>
#include <atomic>
#include <csignal>
#include <thread>
#include <vector>
#include <unordered_map>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <cstring>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sched.h>
#include <cerrno>
#include <pthread.h>

namespace dce {

// Configuration structure
struct ReceiverConfig {
    bool enable_l1 = false;
    bool enable_l2 = false;
    std::string shared_memory_name = "/dce_market_data";
    size_t shared_memory_size = 1024 * 1024 * 100;  // 100MB
    std::string contract_mapping_file = "contract_mapping.txt";
    int l1_cpu_core = -1;  // -1 means no binding
    int l2_cpu_core = -1;
    std::string l1_multicast_addr = "239.1.1.1";
    int l1_multicast_port = 10001;
    std::string l2_multicast_addr = "239.1.1.2";
    int l2_multicast_port = 10002;
    std::string exanic_device = "exanic0";
    int exanic_port = 0;
    
    static ReceiverConfig loadFromFile(const std::string& filename) {
        ReceiverConfig config;
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "Warning: Could not open config file " << filename 
                      << ", using defaults" << std::endl;
            return config;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            // Skip comments and empty lines
            if (line.empty() || line[0] == '#') continue;
            
            std::istringstream iss(line);
            std::string key, value;
            
            if (std::getline(iss, key, '=') && std::getline(iss, value)) {
                // Trim whitespace
                key.erase(0, key.find_first_not_of(" \t"));
                key.erase(key.find_last_not_of(" \t") + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);
                
                if (key == "enable_l1") {
                    config.enable_l1 = (value == "true" || value == "1");
                } else if (key == "enable_l2") {
                    config.enable_l2 = (value == "true" || value == "1");
                } else if (key == "shared_memory_name") {
                    config.shared_memory_name = value;
                } else if (key == "shared_memory_size") {
                    config.shared_memory_size = std::stoull(value);
                } else if (key == "contract_mapping_file") {
                    config.contract_mapping_file = value;
                } else if (key == "l1_cpu_core") {
                    config.l1_cpu_core = std::stoi(value);
                } else if (key == "l2_cpu_core") {
                    config.l2_cpu_core = std::stoi(value);
                } else if (key == "l1_multicast_addr") {
                    config.l1_multicast_addr = value;
                } else if (key == "l1_multicast_port") {
                    config.l1_multicast_port = std::stoi(value);
                } else if (key == "l2_multicast_addr") {
                    config.l2_multicast_addr = value;
                } else if (key == "l2_multicast_port") {
                    config.l2_multicast_port = std::stoi(value);
                } else if (key == "exanic_device") {
                    config.exanic_device = value;
                } else if (key == "exanic_port") {
                    config.exanic_port = std::stoi(value);
                }
            }
        }
        
        return config;
    }
};

// Shared memory manager
class SharedMemory {
private:
    std::string name_;
    size_t size_;
    int fd_;
    void* ptr_;
    
public:
    SharedMemory(const std::string& name, size_t size) 
        : name_(name), size_(size), fd_(-1), ptr_(nullptr) {}
    
    ~SharedMemory() {
        cleanup();
    }
    
    bool initialize() {
        // Create or open shared memory
        fd_ = shm_open(name_.c_str(), O_CREAT | O_RDWR, 0666);
        if (fd_ == -1) {
            std::cerr << "Failed to create shared memory: " << strerror(errno) << std::endl;
            return false;
        }
        
        // Set size
        if (ftruncate(fd_, size_) == -1) {
            std::cerr << "Failed to set shared memory size: " << strerror(errno) << std::endl;
            close(fd_);
            fd_ = -1;
            return false;
        }
        
        // Map to process address space
        ptr_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr_ == MAP_FAILED) {
            std::cerr << "Failed to map shared memory: " << strerror(errno) << std::endl;
            close(fd_);
            fd_ = -1;
            ptr_ = nullptr;
            return false;
        }
        
        std::cout << "Shared memory initialized: " << name_ 
                  << " (size: " << size_ << " bytes)" << std::endl;
        return true;
    }
    
    void cleanup() {
        if (ptr_ != nullptr && ptr_ != MAP_FAILED) {
            munmap(ptr_, size_);
            ptr_ = nullptr;
        }
        
        if (fd_ != -1) {
            close(fd_);
            fd_ = -1;
        }
    }
    
    void* getPtr() const { return ptr_; }
    size_t getSize() const { return size_; }
};

// Contract mapping manager
class ContractMapping {
private:
    std::unordered_map<std::string, int> contract_to_index_;
    std::vector<std::string> index_to_contract_;
    
public:
    bool loadFromFile(const std::string& filename) {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "Warning: Could not open contract mapping file " 
                      << filename << std::endl;
            return false;
        }
        
        std::string line;
        int index = 0;
        
        while (std::getline(file, line)) {
            // Skip comments and empty lines
            if (line.empty() || line[0] == '#') continue;
            
            // Trim whitespace
            line.erase(0, line.find_first_not_of(" \t"));
            line.erase(line.find_last_not_of(" \t") + 1);
            
            contract_to_index_[line] = index;
            index_to_contract_.push_back(line);
            index++;
        }
        
        std::cout << "Loaded " << contract_to_index_.size() 
                  << " contracts from " << filename << std::endl;
        return true;
    }
    
    int getIndex(const std::string& contract) const {
        auto it = contract_to_index_.find(contract);
        if (it != contract_to_index_.end()) {
            return it->second;
        }
        return -1;
    }
    
    const std::string& getContract(int index) const {
        static const std::string empty;
        if (index >= 0 && index < static_cast<int>(index_to_contract_.size())) {
            return index_to_contract_[index];
        }
        return empty;
    }
    
    size_t size() const { return contract_to_index_.size(); }
};

// CPU binding utilities
class Utils {
public:
    static bool bindToCPU(int core) {
        if (core < 0) {
            return true;  // No binding requested
        }
        
        cpu_set_t cpuset;
        CPU_ZERO(&cpuset);
        CPU_SET(core, &cpuset);
        
        if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) != 0) {
            std::cerr << "Failed to bind to CPU core " << core << ": " 
                      << strerror(errno) << std::endl;
            return false;
        }
        
        std::cout << "Thread bound to CPU core " << core << std::endl;
        return true;
    }
    
    static std::string currentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time_t_now = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        char buffer[100];
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", 
                      std::localtime(&time_t_now));
        
        std::ostringstream oss;
        oss << buffer << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
};

// Global signal handling
extern std::atomic<bool> g_running;

inline void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down gracefully..." 
              << std::endl;
    g_running.store(false);
}

inline void setupSignalHandlers() {
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);
    std::cout << "Signal handlers registered (SIGINT, SIGTERM)" << std::endl;
}

} // namespace dce

#endif // SHARED_RECEIVER_BASE_H
