#!/bin/bash
# Remote log viewer for WLED devices
# This script polls the /json/info endpoint to show heap and system info

DEVICE_IP="${1:-10.0.0.87}"
INTERVAL="${2:-2}"

echo "Monitoring WLED at $DEVICE_IP (refresh every ${INTERVAL}s)"
echo "Press Ctrl+C to stop"
echo "=========================================="

while true; do
    clear
    echo "WLED Remote Monitor - $(date '+%H:%M:%S')"
    echo "=========================================="

    # Get device info
    INFO=$(curl -s "http://$DEVICE_IP/json/info" 2>/dev/null)

    if [ $? -eq 0 ] && [ ! -z "$INFO" ]; then
        # Parse key info
        echo "$INFO" | python3 -c "
import sys, json
try:
    data = json.load(sys.stdin)
    print(f\"Device: {data.get('name', 'Unknown')}\")
    print(f\"Version: {data.get('ver', 'Unknown')}\")
    print(f\"Release: {data.get('rel', 'Unknown')}\")
    print(f\"Uptime: {data.get('uptime', 0)} seconds\")
    print()
    print('=== MEMORY INFO ===')
    print(f\"Total Heap: {data.get('totalheap', 0):,} bytes\")
    print(f\"Free Heap: {data.get('freeheap', 0):,} bytes\")
    print(f\"Min Free Heap: {data.get('minfreeheap', 0):,} bytes\")
    print(f\"Free Stack: {data.get('freestack', 0):,} bytes\")
    used = data.get('totalheap', 0) - data.get('freeheap', 0)
    total = data.get('totalheap', 1)
    usage_pct = (used / total) * 100 if total > 0 else 0
    print(f\"Heap Usage: {usage_pct:.1f}% ({used:,} / {total:,} bytes)\")
    print()
    print('=== SYSTEM INFO ===')
    print(f\"LEDs: {data.get('leds', {}).get('count', 0)}\")
    print(f\"FPS: {data.get('leds', {}).get('fps', 0)}\")
    print(f\"Power: {data.get('leds', {}).get('pwr', 0)} mA\")
    print(f\"WiFi RSSI: {data.get('wifi', {}).get('rssi', 0)} dBm\")
    print(f\"WiFi Signal: {data.get('wifi', {}).get('signal', 0)}%\")
    print()
    # Core info
    if 'e32core0text' in data:
        print('=== ESP32 CORE STATUS ===')
        print(f\"Core 0: Code {data.get('e32core0code', 0)} - {data.get('e32core0text', 'OK')}\")
        print(f\"Core 1: Code {data.get('e32core1code', 0)} - {data.get('e32core1text', 'OK')}\")
        print(f\"Last Reset: {data.get('e32text', 'Unknown')}\")
        print()
    # Filesystem
    if 'fs' in data:
        fs = data['fs']
        print('=== FILESYSTEM ===')
        print(f\"Used: {fs.get('u', 0)} KB\")
        print(f\"Total: {fs.get('t', 0)} KB\")
        fs_usage = (fs.get('u', 0) / fs.get('t', 1)) * 100 if fs.get('t', 0) > 0 else 0
        print(f\"FS Usage: {fs_usage:.1f}%\")
except Exception as e:
    print(f'Error parsing JSON: {e}')
    print(sys.stdin.read())
" 2>/dev/null || echo "$INFO" | grep -o '"freeheap":[0-9]*' | cut -d: -f2
    else
        echo "ERROR: Cannot connect to device at $DEVICE_IP"
    fi

    sleep $INTERVAL
done
