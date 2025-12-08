#include "shared_receiver_base.h"
#include <iostream>
#include <vector>
#include <queue>
#include <string>

// L1 Market Data Structure
struct L1MarketData {
    std::string symbol;
    double last_price;
    double bid_price;
    double ask_price;
    int bid_volume;
    int ask_volume;
    long long timestamp;
};

// L1 Receiver Implementation
class DCE_L1_Receiver : public ReceiverBase {
private:
    std::queue<L1MarketData> data_queue;
    int processed_count = 0;
    
    bool initialize_l1() {
        Utils::log_message("Info", "Initializing L1 market data receiver");
        
        if (!config.enable_l1) {
            Utils::log_message("Error", "L1 is not enabled in configuration");
            return false;
        }
        
        return true;
    }
    
    void process_l1_data() {
        Utils::log_message("Info", "L1 receiver processing thread started");
        
        while (!g_shutdown) {
            if (!data_queue.empty()) {
                L1MarketData data = data_queue.front();
                data_queue.pop();
                
                std::cout << "[L1] Symbol: " << data.symbol 
                          << " | Price: " << data.last_price
                          << " | Bid: " << data.bid_price 
                          << " | Ask: " << data.ask_price << std::endl;
                
                processed_count++;
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        Utils::log_message("Info", "L1 processing thread stopped");
    }
    
    void simulate_market_data() {
        Utils::log_message("Info", "L1 data simulation started");
        
        double base_price = 3000.0;
        int symbol_count = 3;
        std::vector<std::string> symbols = {"IF", "IC", "IM"};
        
        while (!g_shutdown) {
            for (int i = 0; i < symbol_count; i++) {
                L1MarketData data;
                data.symbol = symbols[i];
                data.last_price = base_price + i * 100 + (rand() % 100 - 50) / 100.0;
                data.bid_price = data.last_price - 0.5;
                data.ask_price = data.last_price + 0.5;
                data.bid_volume = 1000 + (rand() % 500);
                data.ask_volume = 1000 + (rand() % 500);
                data.timestamp = std::chrono::system_clock::now().time_since_epoch().count();
                
                data_queue.push(data);
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        
        Utils::log_message("Info", "L1 data simulation stopped");
    }
    
public:
    DCE_L1_Receiver(const ReceiverConfig& cfg) : ReceiverBase(cfg) {}
    
    bool start() {
        if (!initialize()) {
            Utils::log_message("Error", "Failed to initialize base receiver");
            return false;
        }
        
        if (!initialize_l1()) {
            Utils::log_message("Error", "Failed to initialize L1 receiver");
            return false;
        }
        
        return true;
    }
    
    void run() override {
        Utils::log_message("Info", "DCE L1 Receiver starting");
        
        std::thread sim_thread(&DCE_L1_Receiver::simulate_market_data, this);
        std::thread process_thread(&DCE_L1_Receiver::process_l1_data, this);
        
        while (!g_shutdown) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        
        sim_thread.join();
        process_thread.join();
    }
    
    void shutdown() override {
        ReceiverBase::shutdown();
        Utils::log_message("Info", "L1 Receiver processed " + std::to_string(processed_count) + " messages");
    }
};

int main(int argc, char* argv[]) {
    std::cout << "========================================\n";
    std::cout << "DCE L1 Market Data Receiver\n";
    std::cout << "========================================\n" << std::endl;
    
    ReceiverConfig config;
    config.enable_l1 = true;
    config.enable_l2 = false;
    
    // Parse command line arguments
    if (argc > 1) {
        config.config_file = argv[1];
        config.load_from_file(argv[1]);
    }
    
    if (argc > 2) {
        config.cpu_core = std::stoi(argv[2]);
    }
    
    DCE_L1_Receiver receiver(config);
    
    if (!receiver.start()) {
        Utils::log_message("Error", "Failed to start L1 receiver");
        return 1;
    }
    
    receiver.run();
    receiver.shutdown();
    
    std::cout << "\n========================================\n";
    std::cout << "DCE L1 Receiver stopped\n";
    std::cout << "========================================\n" << std::endl;
    
    return 0;
}
