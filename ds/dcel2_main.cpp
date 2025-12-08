#include "shared_receiver_base.h"
#include <iostream>
#include <vector>
#include <queue>
#include <string>

// L2 Market Data Structure with additional depth information
struct L2MarketData {
    std::string symbol;
    double last_price;
    std::vector<double> bid_prices;
    std::vector<double> ask_prices;
    std::vector<int> bid_volumes;
    std::vector<int> ask_volumes;
    int depth_level;
    long long timestamp;
    
    L2MarketData() : depth_level(10) {
        bid_prices.resize(depth_level);
        ask_prices.resize(depth_level);
        bid_volumes.resize(depth_level);
        ask_volumes.resize(depth_level);
    }
};

// L2 Receiver Implementation
class DCE_L2_Receiver : public ReceiverBase {
private:
    std::queue<L2MarketData> data_queue;
    int processed_count = 0;
    
    bool initialize_l2() {
        Utils::log_message("Info", "Initializing L2 market data receiver");
        
        if (!config.enable_l2) {
            Utils::log_message("Error", "L2 is not enabled in configuration");
            return false;
        }
        
        return true;
    }
    
    void process_l2_data() {
        Utils::log_message("Info", "L2 receiver processing thread started");
        
        while (!g_shutdown) {
            if (!data_queue.empty()) {
                L2MarketData data = data_queue.front();
                data_queue.pop();
                
                std::cout << "[L2] Symbol: " << data.symbol 
                          << " | Last Price: " << data.last_price
                          << " | Depth Level: " << data.depth_level << std::endl;
                
                std::cout << "  Bid Book (Top 3):" << std::endl;
                for (int i = 0; i < std::min(3, data.depth_level); i++) {
                    std::cout << "    [" << i << "] " << data.bid_prices[i] 
                              << " x " << data.bid_volumes[i] << std::endl;
                }
                
                std::cout << "  Ask Book (Top 3):" << std::endl;
                for (int i = 0; i < std::min(3, data.depth_level); i++) {
                    std::cout << "    [" << i << "] " << data.ask_prices[i] 
                              << " x " << data.ask_volumes[i] << std::endl;
                }
                
                processed_count++;
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        Utils::log_message("Info", "L2 processing thread stopped");
    }
    
    void simulate_market_data() {
        Utils::log_message("Info", "L2 data simulation started");
        
        double base_price = 3000.0;
        int symbol_count = 3;
        std::vector<std::string> symbols = {"IF", "IC", "IM"};
        
        while (!g_shutdown) {
            for (int i = 0; i < symbol_count; i++) {
                L2MarketData data;
                data.symbol = symbols[i];
                data.last_price = base_price + i * 100 + (rand() % 100 - 50) / 100.0;
                data.timestamp = std::chrono::system_clock::now().time_since_epoch().count();
                
                // Simulate order book depth
                for (int depth = 0; depth < data.depth_level; depth++) {
                    data.bid_prices[depth] = data.last_price - (depth + 1) * 0.5;
                    data.ask_prices[depth] = data.last_price + (depth + 1) * 0.5;
                    data.bid_volumes[depth] = 1000 + (rand() % 500) * (10 - depth) / 10;
                    data.ask_volumes[depth] = 1000 + (rand() % 500) * (10 - depth) / 10;
                }
                
                data_queue.push(data);
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }
        
        Utils::log_message("Info", "L2 data simulation stopped");
    }
    
public:
    DCE_L2_Receiver(const ReceiverConfig& cfg) : ReceiverBase(cfg) {}
    
    bool start() {
        if (!initialize()) {
            Utils::log_message("Error", "Failed to initialize base receiver");
            return false;
        }
        
        if (!initialize_l2()) {
            Utils::log_message("Error", "Failed to initialize L2 receiver");
            return false;
        }
        
        return true;
    }
    
    void run() override {
        Utils::log_message("Info", "DCE L2 Receiver starting");
        
        std::thread sim_thread(&DCE_L2_Receiver::simulate_market_data, this);
        std::thread process_thread(&DCE_L2_Receiver::process_l2_data, this);
        
        while (!g_shutdown) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        
        sim_thread.join();
        process_thread.join();
    }
    
    void shutdown() override {
        ReceiverBase::shutdown();
        Utils::log_message("Info", "L2 Receiver processed " + std::to_string(processed_count) + " messages");
    }
};

int main(int argc, char* argv[]) {
    std::cout << "========================================\n";
    std::cout << "DCE L2 Market Data Receiver\n";
    std::cout << "========================================\n" << std::endl;
    
    ReceiverConfig config;
    config.enable_l1 = false;
    config.enable_l2 = true;
    
    // Parse command line arguments
    if (argc > 1) {
        config.config_file = argv[1];
        config.load_from_file(argv[1]);
    }
    
    if (argc > 2) {
        config.cpu_core = std::stoi(argv[2]);
    }
    
    DCE_L2_Receiver receiver(config);
    
    if (!receiver.start()) {
        Utils::log_message("Error", "Failed to start L2 receiver");
        return 1;
    }
    
    receiver.run();
    receiver.shutdown();
    
    std::cout << "\n========================================\n";
    std::cout << "DCE L2 Receiver stopped\n";
    std::cout << "========================================\n" << std::endl;
    
    return 0;
}
