#include "shared_receiver_base.h"
#include <iomanip>
#include <chrono>

namespace dce {
    std::atomic<bool> g_running(true);
}

// Simulated L2 market data structure (more detailed than L1)
struct L2MarketData {
    char contract[32];
    double bid_prices[10];
    double ask_prices[10];
    int32_t bid_volumes[10];
    int32_t ask_volumes[10];
    int32_t bid_orders[10];
    int32_t ask_orders[10];
    int64_t timestamp;
    int32_t depth_levels;
};

// L2 V7 Direct Exanic Async Handler
class dceL2V7Direct_exanic_async {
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
    std::atomic<uint64_t> depth_updates_;
    
public:
    dceL2V7Direct_exanic_async(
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
        , packets_processed_(0)
        , depth_updates_(0) {}
    
    bool initialize() {
        std::cout << "Initializing L2 receiver:" << std::endl;
        std::cout << "  Multicast: " << multicast_addr_ << ":" << multicast_port_ << std::endl;
        std::cout << "  ExaNIC: " << exanic_device_ << " port " << exanic_port_ << std::endl;
        std::cout << "  Protocol: DCE V7 Direct" << std::endl;
        
        // In a real implementation, this would:
        // 1. Initialize ExaNIC device
        // 2. Subscribe to multicast group for L2 data
        // 3. Set up receive buffers for high-frequency L2 updates
        // 4. Configure hardware filters for L2 packets
        // 5. Initialize L2 order book state
        
        std::cout << "L2 receiver initialized successfully" << std::endl;
        return true;
    }
    
    void start() {
        std::cout << "Starting L2 receiver processing loop..." << std::endl;
        
        while (running_.load()) {
            // In a real implementation, this would:
            // 1. Receive L2 packets from ExaNIC with minimal latency
            // 2. Parse L2 market depth data (DCE V7 protocol)
            // 3. Update order book state
            // 4. Look up contract index
            // 5. Write full depth to shared memory
            
            // Simulate receiving and processing L2 packets
            if (simulateReceivePacket()) {
                packets_received_++;
                
                L2MarketData data;
                if (parseL2Packet(data)) {
                    packets_processed_++;
                    depth_updates_ += data.depth_levels;
                    writeToSharedMemory(data);
                }
            }
            
            // Sleep to avoid busy loop in simulation
            // In real impl, this would be a tight loop with ExaNIC polling
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        std::cout << "L2 receiver stopped. Packets: received=" << packets_received_
                  << ", processed=" << packets_processed_
                  << ", depth updates=" << depth_updates_ << std::endl;
    }
    
    void shutdown() {
        std::cout << "Shutting down L2 receiver..." << std::endl;
        running_.store(false);
        
        // In a real implementation, this would:
        // 1. Close ExaNIC device
        // 2. Unsubscribe from multicast
        // 3. Free order book state
        // 4. Release resources
        
        std::cout << "L2 receiver shutdown complete" << std::endl;
    }
    
    uint64_t getPacketsReceived() const { return packets_received_.load(); }
    uint64_t getPacketsProcessed() const { return packets_processed_.load(); }
    uint64_t getDepthUpdates() const { return depth_updates_.load(); }
    
private:
    bool simulateReceivePacket() {
        // Simulate L2 packet arrival (higher frequency than L1)
        static int counter = 0;
        return (++counter % 5 == 0);
    }
    
    bool parseL2Packet(L2MarketData& data) {
        // Simulate parsing L2 depth packet
        std::snprintf(data.contract, sizeof(data.contract), "i2501");
        data.depth_levels = 10;
        
        // Simulate 10-level depth data
        for (int i = 0; i < 10; i++) {
            data.bid_prices[i] = 3500.0 - i * 0.5;
            data.ask_prices[i] = 3501.0 + i * 0.5;
            data.bid_volumes[i] = (10 - i) * 100;
            data.ask_volumes[i] = (10 - i) * 100;
            data.bid_orders[i] = (10 - i) * 5;
            data.ask_orders[i] = (10 - i) * 5;
        }
        
        data.timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        return true;
    }
    
    void writeToSharedMemory(const L2MarketData& data) {
        if (!shared_memory_ || !contract_mapping_) return;
        
        int index = contract_mapping_->getIndex(data.contract);
        if (index < 0) return;
        
        // Write to shared memory at calculated offset
        // L2 data typically uses separate memory region from L1
        void* ptr = shared_memory_->getPtr();
        if (ptr) {
            // Offset L2 data by a fixed amount (e.g., half the shared memory)
            size_t l2_base_offset = shared_memory_->getSize() / 2;
            size_t offset = l2_base_offset + index * sizeof(L2MarketData);
            
            if (offset + sizeof(L2MarketData) <= shared_memory_->getSize()) {
                std::memcpy(static_cast<char*>(ptr) + offset, &data, sizeof(L2MarketData));
            }
        }
    }
};

class L2ReceiverApplication {
private:
    dce::ReceiverConfig config_;
    std::unique_ptr<dce::SharedMemory> shared_memory_;
    std::unique_ptr<dce::ContractMapping> contract_mapping_;
    std::unique_ptr<dceL2V7Direct_exanic_async> l2_handler_;
    std::unique_ptr<std::thread> l2_thread_;
    
public:
    bool initialize(const std::string& config_file) {
        std::cout << "========================================" << std::endl;
        std::cout << "DCE L2 Market Data Receiver" << std::endl;
        std::cout << "========================================" << std::endl;
        
        // Load configuration
        std::cout << "\nLoading configuration from " << config_file << "..." << std::endl;
        config_ = dce::ReceiverConfig::loadFromFile(config_file);
        
        // Check if L2 is enabled
        if (!config_.enable_l2) {
            std::cerr << "ERROR: L2 is not enabled in configuration!" << std::endl;
            return false;
        }
        
        std::cout << "L2 receiver is enabled" << std::endl;
        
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
        
        // Initialize L2 handler
        std::cout << "\nInitializing L2 handler..." << std::endl;
        l2_handler_ = std::make_unique<dceL2V7Direct_exanic_async>(
            config_.l2_multicast_addr,
            config_.l2_multicast_port,
            config_.exanic_device,
            config_.exanic_port,
            shared_memory_.get(),
            contract_mapping_.get(),
            dce::g_running);
        
        if (!l2_handler_->initialize()) {
            std::cerr << "Failed to initialize L2 handler" << std::endl;
            return false;
        }
        
        std::cout << "\nInitialization complete!" << std::endl;
        return true;
    }
    
    void start() {
        std::cout << "\n========================================" << std::endl;
        std::cout << "Starting L2 receiver thread..." << std::endl;
        std::cout << "========================================\n" << std::endl;
        
        // Start L2 handler thread with CPU binding
        l2_thread_ = std::make_unique<std::thread>([this]() {
            // Bind to CPU if specified
            if (config_.l2_cpu_core >= 0) {
                dce::Utils::bindToCPU(config_.l2_cpu_core);
            }
            
            // Run L2 handler
            l2_handler_->start();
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
        if (l2_thread_ && l2_thread_->joinable()) {
            l2_thread_->join();
        }
    }
    
    void shutdown() {
        std::cout << "\n========================================" << std::endl;
        std::cout << "Shutting down L2 receiver..." << std::endl;
        std::cout << "========================================" << std::endl;
        
        dce::g_running.store(false);
        
        if (l2_handler_) {
            l2_handler_->shutdown();
        }
        
        if (l2_thread_ && l2_thread_->joinable()) {
            l2_thread_->join();
        }
        
        printStatistics();
        
        std::cout << "\nGraceful shutdown complete" << std::endl;
    }
    
private:
    void printStatistics() {
        if (l2_handler_) {
            std::cout << "[" << dce::Utils::currentTimestamp() << "] "
                      << "L2 Stats - Received: " << l2_handler_->getPacketsReceived()
                      << ", Processed: " << l2_handler_->getPacketsProcessed()
                      << ", Depth Updates: " << l2_handler_->getDepthUpdates()
                      << std::endl;
        }
    }
};

int main(int argc, char* argv[]) {
    std::string config_file = "dce_receiver.conf";
    
    if (argc > 1) {
        config_file = argv[1];
    }
    
    L2ReceiverApplication app;
    
    if (!app.initialize(config_file)) {
        std::cerr << "Failed to initialize L2 receiver application" << std::endl;
        return 1;
    }
    
    app.start();
    app.shutdown();
    
    return 0;
}
