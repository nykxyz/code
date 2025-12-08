#!/bin/bash

# Test script to verify both L1 and L2 receivers can run simultaneously

echo "========================================="
echo "DCE Receivers - Simultaneous Test"
echo "========================================="
echo ""

# Clean up any existing shared memory
echo "Cleaning up existing shared memory..."
rm -f /dev/shm/dce_market_data 2>/dev/null

# Build directory
BUILD_DIR="/tmp/dce_test_build"
rm -rf $BUILD_DIR
mkdir -p $BUILD_DIR
cd $BUILD_DIR

# Compile the receivers
echo "Compiling receivers..."
g++ -std=c++20 -O2 /home/engine/project/dce_l1_receiver.cpp -o dce_l1_receiver -lpthread -lrt
g++ -std=c++20 -O2 /home/engine/project/dce_l2_receiver.cpp -o dce_l2_receiver -lpthread -lrt

if [ ! -f dce_l1_receiver ] || [ ! -f dce_l2_receiver ]; then
    echo "ERROR: Compilation failed!"
    exit 1
fi

echo "Compilation successful!"
echo ""

# Start L1 receiver
echo "Starting L1 receiver..."
./dce_l1_receiver /home/engine/project/dce_receiver.conf > l1.log 2>&1 &
L1_PID=$!
echo "L1 receiver started (PID: $L1_PID)"

# Give L1 time to initialize
sleep 1

# Start L2 receiver
echo "Starting L2 receiver..."
./dce_l2_receiver /home/engine/project/dce_receiver.conf > l2.log 2>&1 &
L2_PID=$!
echo "L2 receiver started (PID: $L2_PID)"

# Let them run for a bit
echo ""
echo "Letting both receivers run for 5 seconds..."
sleep 5

# Check if both are still running
if kill -0 $L1_PID 2>/dev/null && kill -0 $L2_PID 2>/dev/null; then
    echo "✓ Both receivers are running successfully!"
else
    echo "✗ One or both receivers failed!"
    exit 1
fi

# Gracefully shutdown
echo ""
echo "Shutting down receivers..."
kill -TERM $L1_PID 2>/dev/null
kill -TERM $L2_PID 2>/dev/null

# Wait for clean shutdown
sleep 2

# Check logs
echo ""
echo "========================================="
echo "L1 Receiver Output (last 10 lines):"
echo "========================================="
tail -10 l1.log

echo ""
echo "========================================="
echo "L2 Receiver Output (last 10 lines):"
echo "========================================="
tail -10 l2.log

echo ""
echo "========================================="
echo "Test completed successfully!"
echo "========================================="
