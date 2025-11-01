#!/bin/bash

# Flash and Reset Script for nRF9151 Feather
# This script flashes the firmware and then resets the chip

set -e  # Exit on any error

echo "=== nRF9151 Feather Flash and Reset Script ==="
echo "Timestamp: $(date)"
echo

# Change to the nrf_cloud_multi_service_5 sample directory
# echo "📁 Changing to samples/nrf_cloud_multi_service_5 directory..."
# cd samples/nrf_cloud_multi_service_5
echo "Current directory: $(pwd)"
echo



# # Change to the nrf_sample directory
# echo "📁 Changing to samples/active_sleep directory..."
# cd samples/active_sleep
# echo "Current directory: $(pwd)"
# echo

# Check if build/merged.hex exists
if [ ! -f "build/merged.hex" ]; then
    echo "❌ Error: build/merged.hex not found!"
    echo "Please build your project first with 'west build'"
    exit 1
fi


echo "📦 Found build/merged.hex"
echo "🔍 Checking probe connection..."

# Check if probe is available
if ! probe-rs list | grep -q "Probe"; then
    echo "❌ Error: No probe found!"
    echo "Please check your debug probe connection"
    probe-rs list
    exit 1
fi

echo "✅ Probe connected"
echo

# Flash the firmware
echo "🚀 Flashing firmware to nRF9151..."
echo "Command: probe-rs download --chip nRF9151_xxAA --binary-format hex build/merged.hex"
echo

probe-rs download --chip nRF9151_xxAA --binary-format hex build/merged.hex

# Wait for download to finish (probe-rs download is synchronous, so this line runs after completion)
echo "✅ Firmware flashed successfully!"
echo

# Wait a moment for flash to complete
echo "⏳ Waiting 2 seconds..."
sleep 1

# Reset the chip
echo "🔄 Resetting nRF9151..."
echo "Command: probe-rs reset --chip nRF9151_xxAA"
echo

probe-rs reset --chip nRF9151_xxAA

echo "✅ Reset completed successfully!"
echo
echo "🎉 Flash and reset completed successfully!"
echo "You can now connect to the serial console to see output:"
echo "   screen /dev/ttyACM0 115200"
echo
echo "=== Script completed at $(date) ==="