# DCE Market Data Receivers

This directory contains two separate market data receiver programs for the Dalian Commodity Exchange (DCE):

## Programs

### 1. dce_l1_receiver
Handles L1 (Level 1) market data including:
- Last traded price
- Best bid/ask prices
- Volume data
- Basic market information

**Usage:**
```bash
./dce_l1_receiver [config_file]
```

**Requirements:**
- `enable_l1=true` must be set in the configuration file
- ExaNIC device access (for production)
- Proper multicast network configuration

### 2. dce_l2_receiver
Handles L2 (Level 2) market data including:
- Full order book depth (10 levels by default)
- Bid/Ask prices and volumes for each level
- Order counts at each price level
- High-frequency market depth updates

**Usage:**
```bash
./dce_l2_receiver [config_file]
```

**Requirements:**
- `enable_l2=true` must be set in the configuration file
- ExaNIC device access (for production)
- Proper multicast network configuration

## Configuration

Both programs share the same configuration file format (`dce_receiver.conf`):

```ini
# Enable/Disable receivers
enable_l1=true
enable_l2=true

# Shared Memory
shared_memory_name=/dce_market_data
shared_memory_size=104857600

# Contract Mapping
contract_mapping_file=contract_mapping.txt

# CPU Affinity (-1 to disable)
l1_cpu_core=2
l2_cpu_core=3

# L1 Configuration
l1_multicast_addr=239.1.1.1
l1_multicast_port=10001

# L2 Configuration
l2_multicast_addr=239.1.1.2
l2_multicast_port=10002

# ExaNIC Hardware
exanic_device=exanic0
exanic_port=0
```

## Shared Components

Both programs use common infrastructure from `shared_receiver_base.h`:

- **ReceiverConfig**: Configuration loading and management
- **SharedMemory**: POSIX shared memory initialization and management
- **ContractMapping**: Contract symbol to index mapping
- **Utils**: CPU binding and utility functions
- **Signal Handling**: Graceful shutdown on SIGINT/SIGTERM

## Building

```bash
mkdir build && cd build
cmake ..
make
```

This will produce two executables:
- `dce_l1_receiver`
- `dce_l2_receiver`

## Running

### Run L1 receiver only:
1. Set `enable_l1=true` and `enable_l2=false` in config
2. Run: `./dce_l1_receiver dce_receiver.conf`

### Run L2 receiver only:
1. Set `enable_l1=false` and `enable_l2=true` in config
2. Run: `./dce_l2_receiver dce_receiver.conf`

### Run both (in separate terminals):
1. Set both `enable_l1=true` and `enable_l2=true` in config
2. Terminal 1: `./dce_l1_receiver dce_receiver.conf`
3. Terminal 2: `./dce_l2_receiver dce_receiver.conf`

## Features

### Both Programs Include:
- ✅ Independent compilation and execution
- ✅ Configuration-driven enable/disable
- ✅ Shared memory initialization
- ✅ Contract mapping support
- ✅ Signal handling (SIGINT, SIGTERM)
- ✅ CPU core binding
- ✅ Thread management
- ✅ Statistics reporting
- ✅ Graceful shutdown

### L1-Specific:
- Optimized for basic market data
- Lower update frequency
- Smaller memory footprint

### L2-Specific:
- Full order book depth processing
- Higher update frequency
- DCE V7 protocol support
- Separate shared memory region

## Contract Mapping

The `contract_mapping.txt` file maps contract symbols to array indices:

```
i2501
i2502
m2501
m2502
...
```

Each line represents a contract, and its line number (0-based) is used as the index in shared memory.

## Performance Considerations

- Use CPU binding to reduce context switching and cache misses
- Run on isolated CPU cores for best latency
- Ensure ExaNIC firmware is up to date
- Monitor packet loss using statistics output
- Adjust shared memory size based on contract count

## Troubleshooting

**Problem**: "L1/L2 is not enabled in configuration"
- **Solution**: Check `enable_l1` or `enable_l2` is set to `true` in config file

**Problem**: "Failed to initialize shared memory"
- **Solution**: Check permissions, ensure `/dev/shm` is writable
- **Solution**: Try `sudo` or adjust shared memory limits

**Problem**: "Failed to bind to CPU core"
- **Solution**: Ensure core number is valid for your system
- **Solution**: May require elevated privileges

**Problem**: No packets received
- **Solution**: Check multicast configuration and network connectivity
- **Solution**: Verify ExaNIC device is properly configured
- **Solution**: Check firewall rules

## Architecture

```
┌─────────────────────┐         ┌─────────────────────┐
│  dce_l1_receiver    │         │  dce_l2_receiver    │
│                     │         │                     │
│  ┌───────────────┐  │         │  ┌───────────────┐  │
│  │ L1 Handler    │  │         │  │ L2 Handler    │  │
│  │ (ExaNIC)      │  │         │  │ (ExaNIC)      │  │
│  └───────┬───────┘  │         │  └───────┬───────┘  │
│          │          │         │          │          │
│  ┌───────▼───────┐  │         │  ┌───────▼───────┐  │
│  │ Shared Memory │  │◄────────┼─►│ Shared Memory │  │
│  │  (L1 Region)  │  │         │  │  (L2 Region)  │  │
│  └───────────────┘  │         │  └───────────────┘  │
│                     │         │                     │
│  ┌───────────────┐  │         │  ┌───────────────┐  │
│  │ Contract Map  │  │◄────────┼─►│ Contract Map  │  │
│  └───────────────┘  │         │  └───────────────┘  │
└─────────────────────┘         └─────────────────────┘
```

## License

See main project LICENSE file.
