# DCE Market Data Receivers

This directory contains two separate market data receiver programs for DCE (Dalian Commodity Exchange):

## Programs

### 1. dce_l1_receiver
Handles Level 1 market data (best bid/ask prices and volumes).

**Features:**
- L1 market data processing
- Real-time price updates
- Best bid/ask tracking
- CPU core binding support
- Graceful shutdown handling

**Usage:**
```bash
./dce_l1_receiver [config_file] [cpu_core]
```

**Example:**
```bash
./dce_l1_receiver dce_receiver.conf 0  # Run on CPU core 0
./dce_l1_receiver dce_receiver.conf    # Run without CPU binding
```

### 2. dce_l2_receiver
Handles Level 2 market data (order book with multiple depth levels).

**Features:**
- L2 market data processing
- Full order book depth (10 levels by default)
- Bid/ask depth tracking
- CPU core binding support
- Graceful shutdown handling

**Usage:**
```bash
./dce_l2_receiver [config_file] [cpu_core]
```

**Example:**
```bash
./dce_l2_receiver dce_receiver.conf 1  # Run on CPU core 1
./dce_l2_receiver dce_receiver.conf    # Run without CPU binding
```

## Shared Components

### shared_receiver_base.h
Common header containing:
- `ReceiverConfig`: Configuration structure
- `ReceiverBase`: Base receiver class with common functionality
- `SharedMemory`: Shared memory handler for inter-process communication
- `Utils`: Utility functions (CPU binding, logging, timestamp generation)
- `ContractMapping`: Contract mapping structure
- Signal handlers for graceful shutdown

## Configuration

Create or modify `dce_receiver.conf`:

```ini
enable_l1=true
enable_l2=false
cpu_core=-1
log_file=/var/log/dce_receiver.log
```

### Configuration Options:
- `enable_l1`: Enable/disable L1 receiver (true/false)
- `enable_l2`: Enable/disable L2 receiver (true/false)
- `cpu_core`: CPU core to bind receiver thread (-1 for no binding)
- `log_file`: Path to log file (optional)

## Data Structures

### L1 Market Data
```cpp
struct L1MarketData {
    std::string symbol;      // Contract symbol (e.g., "IF")
    double last_price;       // Last traded price
    double bid_price;        // Best bid price
    double ask_price;        // Best ask price
    int bid_volume;          // Best bid volume
    int ask_volume;          // Best ask volume
    long long timestamp;     // Data timestamp
};
```

### L2 Market Data
```cpp
struct L2MarketData {
    std::string symbol;                    // Contract symbol
    double last_price;                     // Last traded price
    std::vector<double> bid_prices;        // Bid prices by depth
    std::vector<double> ask_prices;        // Ask prices by depth
    std::vector<int> bid_volumes;          // Bid volumes by depth
    std::vector<int> ask_volumes;          // Ask volumes by depth
    int depth_level;                       // Number of depth levels
    long long timestamp;                   // Data timestamp
};
```

## Building

### Build only the receivers:
```bash
cmake -DSKIP_ARRAY_DEMO=ON -DSKIP_DEMO=ON -B build
cd build
make
```

### Build all targets:
```bash
cmake -B build
cd build
make
```

## Running

### L1 Receiver
```bash
./build/dce_l1_receiver
# Or with configuration file and CPU binding
./build/dce_l1_receiver ds/dce_receiver.conf 0
```

### L2 Receiver
```bash
./build/dce_l2_receiver
# Or with configuration file and CPU binding
./build/dce_l2_receiver ds/dce_receiver.conf 1
```

### Shutdown
Send SIGINT or SIGTERM to gracefully shutdown:
```bash
kill -SIGINT <receiver_pid>
# or
Ctrl+C
```

## Implementation Notes

### Shared Functionality
- Both receivers inherit from `ReceiverBase` which provides:
  - Signal handling for graceful shutdown
  - CPU core binding
  - Contract mapping loading
  - Configuration management
  - Shared memory access

### Thread Management
- Each receiver runs two threads:
  1. **Data Simulation Thread**: Generates sample market data
  2. **Processing Thread**: Processes and outputs the data

### Signal Handling
Both receivers properly handle:
- `SIGINT` (Ctrl+C)
- `SIGTERM` (termination signal)

This ensures graceful shutdown with proper cleanup.

### Logging
All important events are logged with timestamps:
- Initialization
- Data processing
- Shutdown
- Statistics

## Development

### Adding New Features
When extending the receivers:
1. Add shared code to `shared_receiver_base.h`
2. Implement specific logic in `dce_l1_receiver.cpp` or `dce_l2_receiver.cpp`
3. Maintain separation of L1 and L2 specific code
4. Test both programs independently

### Performance Optimization
- CPU core binding ensures optimal CPU cache locality
- Separate threads prevent blocking on data processing
- Queue-based data flow allows independent simulation and processing

## Testing

Both receivers include built-in data simulation for testing:
- L1 receiver generates sample L1 quotes every 500ms
- L2 receiver generates sample L2 quotes every 1000ms

To test:
```bash
timeout 5 ./build/dce_l1_receiver  # Run for 5 seconds
timeout 5 ./build/dce_l2_receiver  # Run for 5 seconds
```

## Future Enhancements

Potential improvements:
- Real network data ingestion (multicast/unicast)
- Persistent storage of received data
- Real-time statistics (throughput, latency)
- Performance profiling and optimization
- Hot reload of configuration
- Multiple receiver instances coordination
