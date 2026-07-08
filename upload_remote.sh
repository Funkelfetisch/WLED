#!/bin/bash
# Remote OTA upload script for WLED devices

# Default values
DEVICE_IP="10.0.0.87"
ENV="WLED_helio_esp32s3"

# Parse command line arguments
if [ "$1" != "" ]; then
    DEVICE_IP=$1
fi

if [ "$2" != "" ]; then
    ENV=$2
fi

# Find the firmware file
FIRMWARE_FILE="build_output/firmware/${ENV}_0x00.bin"

if [ ! -f "$FIRMWARE_FILE" ]; then
    echo "❌ Firmware file not found: $FIRMWARE_FILE"
    echo "Building firmware first..."
    pio run -e $ENV
fi

if [ ! -f "$FIRMWARE_FILE" ]; then
    echo "❌ Build failed or firmware not found"
    exit 1
fi

echo "📤 Uploading $FIRMWARE_FILE to $DEVICE_IP..."
echo ""

# Upload using curl
curl -v -F "update=@$FIRMWARE_FILE" http://$DEVICE_IP/update

if [ $? -eq 0 ]; then
    echo ""
    echo "✅ Upload successful! Device is rebooting..."
    echo "⏳ Wait ~10 seconds, then check: http://$DEVICE_IP"
else
    echo ""
    echo "❌ Upload failed. Check if device is reachable:"
    echo "   ping $DEVICE_IP"
fi
