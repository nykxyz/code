#include "shared_receiver_base.h"
#include <iomanip>
#include <chrono>

namespace dce {
    std::atomic<bool> g_running(true);
}

// Simulated L1 market data structure
struct L1MarketData {
    char contract[32];
    double last_price;
    double bid_price;
    double ask_price;
    int64_t volume;
    int64_t timestamp;
};

// L1 Multi Exanic Async Handler
class dceL1Multi_exanic_async {
private:
    std::string multicast_addr_;
    int multicast_port_;
    std::string exanic_device_;
    int exanic_port_;
    dce::SharedMemory* shared_memory_;
    const dce::ContractMapping* contract_mapping_;
    std::atomic<bool>& running_;
    std::atomic<uint64_t> packets_received_;
    std::atomic<uint64_t> packets_processed_;
    
public:
    dceL1Multi_exanic_async(
        const std::string& multicast_addr,
        int multicast_port,
        const std::string& exanic_device,
        int exanic_port,
        dce::SharedMemory* shared_memory,
        const dce::ContractMapping* contract_mapping,
        std::atomic<bool>& running)
        : multicast_addr_(multicast_addr)
        , multicast_port_(multicast_port)
        , exanic_device_(exanic_device)
        , exanic_port_(exanic_port)
        , shared_memory_(shared_memory)
        , contract_mapping_(contract_mapping)
        , running_(running)
        , packets_received_(0)
        , packets_processed_(0) {}
    
    bool initialize() {
        std::cout << "Initializing L1 receiver:" << std::endl;
        std::cout << "  Multicast: " << multicast_addr_ << ":" << multicast_port_ << std::endl;
        std::cout << "  ExaNIC: " << exanic_device_ << " port " << exanic_port_ << std::endl;
        
        // In a real implementation, this would:
        // 1. Initialize ExaNIC device
        // 2. Subscribe to multicast group
        // 3. Set up receive buffers
        // 4. Configure hardware filters
        
        std::cout << "L1 receiver initialized successfully" << std::endl;
        return true;
    }
    
    void start() {
        std::cout << "Starting L1 receiver processing loop..." << std::endl;
        
        while (running_.load()) {
            // In a real implementation, this would:
            // 1. Receive packets from ExaNIC
            // 2. Parse L1 market data
            // 3. Look up contract index
            // 4. Write to shared memory
            
            // Simulate receiving and processing packets
            if (simulateReceivePacket()) {
                packets_received_++;
                
                L1MarketData data;
                if (parseL1Packet(data)) {
                    packets_processed_++;
                    writeToSharedMemory(data);
                }
            }
            
            // Sleep to avoid busy loop in simulation
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        std::cout << "L1 receiver stopped. Packets: received=" << packets_received_
                  << ", processed=" << packets_processed_ << std::endl;
    }
    
    void shutdown() {
        std::cout << "Shutting down L1 receiver..." << std::endl;
        running_.store(false);
        
        // In a real implementation, this would:
        // 1. Close ExaNIC device
        // 2. Unsubscribe from multicast
        // 3. Free resources
        
        std::cout << "L1 receiver shutdown complete" << std::endl;
    }
    
    uint64_t getPacketsReceived() const { return packets_received_.load(); }
    uint64_t getPacketsProcessed() const { return packets_processed_.load(); }
    
private:
    bool simulateReceivePacket() {
        // Simulate packet arrival (in real impl, this checks ExaNIC)
        static int counter = 0;
        return (++counter % 10 == 0);
    }
    
    bool parseL1Packet(L1MarketData& data) {
        // Simulate parsing L1 packet
        std::snprintf(data.contract, sizeof(data.contract), "i2501");
        data.last_price = 3500.5;
        data.bid_price = 3500.0;
        data.ask_price = 3501.0;
        data.volume = 12345;
        data.timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        return true;
    }
    
    void writeToSharedMemory(const L1MarketData& data) {
        if (!shared_memory_ || !contract_mapping_) return;
        
        int index = contract_mapping_->getIndex(data.contract);
        if (index < 0) return;
        
        // Write to shared memory at calculated offset
        // In real impl, use proper synchronization and layout
        void* ptr = shared_memory_->getPtr();
        if (ptr) {
            size_t offset = index * sizeof(L1MarketData);
            if (offset + sizeof(L1MarketData) <= shared_memory_->getSize()) {
                std::memcpy(static_cast<char*>(ptr) + offset, &data, sizeof(L1MarketData));
            }
        }
    }
};

class L1ReceiverApplication {
private:
    dce::ReceiverConfig config_;
    std::unique_ptr<dce::SharedMemory> shared_memory_;
    std::unique_ptr<dce::ContractMapping> contract_mapping_;
    std::unique_ptr<dceL1Multi_exanic_async> l1_handler_;
    std::unique_ptr<std::thread> l1_thread_;
    
public:
    bool initialize(const std::string& config_file) {
        std::cout << "========================================" << std::endl;
        std::cout << "DCE L1 Market Data Receiver" << std::endl;
        std::cout << "========================================" << std::endl;
        
        // Load configuration
        std::cout << "\nLoading configuration from " << config_file << "..." << std::endl;
        config_ = dce::ReceiverConfig::loadFromFile(config_file);
        
        // Check if L1 is enabled
        if (!config_.enable_l1) {
            std::cerr << "ERROR: L1 is not enabled in configuration!" << std::endl;
            return false;
        }
        
        std::cout << "L1 receiver is enabled" << std::endl;
        
        // Setup signal handlers
        dce::setupSignalHandlers();
        
        // Initialize shared memory
        std::cout << "\nInitializing shared memory..." << std::endl;
        shared_memory_ = std::make_unique<dce::SharedMemory>(
            config_.shared_memory_name, config_.shared_memory_size);
        
        if (!shared_memory_->initialize()) {
            std::cerr << "Failed to initialize shared memory" << std::endl;
            return false;
        }
        
        // Load contract mapping
        std::cout << "\nLoading contract mapping..." << std::endl;
        contract_mapping_ = std::make_unique<dce::ContractMapping>();
        if (!contract_mapping_->loadFromFile(config_.contract_mapping_file)) {
            std::cerr << "Warning: Failed to load contract mapping, continuing anyway..." 
                      << std::endl;
        }
        
        // Initialize L1 handler
        std::cout << "\nInitializing L1 handler..." << std::endl;
        l1_handler_ = std::make_unique<dceL1Multi_exanic_async>(
            config_.l1_multicast_addr,
            config_.l1_multicast_port,
            config_.exanic_device,
            config_.exanic_port,
            shared_memory_.get(),
            contract_mapping_.get(),
            dce::g_running);
        
        if (!l1_handler_->initialize()) {
            std::cerr << "Failed to initialize L1 handler" << std::endl;
            return false;
        }
        
        std::cout << "\nInitialization complete!" << std::endl;
        return true;
    }
    
    void start() {
        std::cout << "\n========================================" << std::endl;
        std::cout << "Starting L1 receiver thread..." << std::endl;
        std::cout << "========================================\n" << std::endl;
        
        // Start L1 handler thread with CPU binding
        l1_thread_ = std::make_unique<std::thread>([this]() {
            // Bind to CPU if specified
            if (config_.l1_cpu_core >= 0) {
                dce::Utils::bindToCPU(config_.l1_cpu_core);
            }
            
            // Run L1 handler
            l1_handler_->start();
        });
        
        // Main monitoring loop
        auto last_stats_time = std::chrono::steady_clock::now();
        while (dce::g_running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            
            // Print statistics every 5 seconds
            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(now - last_stats_time).count() >= 5) {
                printStatistics();
                last_stats_time = now;
            }
        }
        
        // Wait for thread to complete
        if (l1_thread_ && l1_thread_->joinable()) {
            l1_thread_->join();
        }
    }
    
    void shutdown() {
        std::cout << "\n========================================" << std::endl;
        std::cout << "Shutting down L1 receiver..." << std::endl;
        std::cout << "========================================" << std::endl;
        
        dce::g_running.store(false);
        
        if (l1_handler_) {
            l1_handler_->shutdown();
        }
        
        if (l1_thread_ && l1_thread_->joinable()) {
            l1_thread_->join();
        }
        
        printStatistics();
        
        std::cout << "\nGraceful shutdown complete" << std::endl;
    }
    
private:
    void printStatistics() {
        if (l1_handler_) {
            std::cout << "[" << dce::Utils::currentTimestamp() << "] "
                      << "L1 Stats - Received: " << l1_handler_->getPacketsReceived()
                      << ", Processed: " << l1_handler_->getPacketsProcessed()
                      << std::endl;
        }
    }
};

int main(int argc, char* argv[]) {
    std::string config_file = "dce_receiver.conf";
    
    if (argc > 1) {
        config_file = argv[1];
    }
    
    L1ReceiverApplication app;
    
    if (!app.initialize(config_file)) {
        std::cerr << "Failed to initialize L1 receiver application" << std::endl;
        return 1;
    }
    
    app.start();
    app.shutdown();
    
    return 0;
}
