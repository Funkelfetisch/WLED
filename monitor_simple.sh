#!/bin/bash
# Simple WLED memory monitor - works in Git Bash on Windows

DEVICE_IP="${1:-10.0.0.87}"

echo "WLED Memory Monitor - $DEVICE_IP"
echo "Press Ctrl+C to stop"
echo "========================================"

while true; do
    RESPONSE=$(curl -s "http://$DEVICE_IP/json/info" 2>/dev/null)

    if [ $? -eq 0 ] && [ ! -z "$RESPONSE" ]; then
        TIMESTAMP=$(date '+%H:%M:%S')

        # Extract values using grep and cut
        FREEHEAP=$(echo "$RESPONSE" | grep -o '"freeheap":[0-9]*' | cut -d: -f2)
        MINFREE=$(echo "$RESPONSE" | grep -o '"minfreeheap":[0-9]*' | cut -d: -f2)
        TOTALHEAP=$(echo "$RESPONSE" | grep -o '"totalheap":[0-9]*' | cut -d: -f2)
        UPTIME=$(echo "$RESPONSE" | grep -o '"uptime":[0-9]*' | cut -d: -f2)

        if [ ! -z "$FREEHEAP" ] && [ ! -z "$TOTALHEAP" ]; then
            USED=$((TOTALHEAP - FREEHEAP))
            PERCENT=$((USED * 100 / TOTALHEAP))

            # Color coding based on free heap
            if [ $FREEHEAP -lt 30000 ]; then
                STATUS="🔴 CRITICAL"
            elif [ $FREEHEAP -lt 50000 ]; then
                STATUS="🟡 WARNING"
            else
                STATUS="🟢 OK"
            fi

            printf "\r[$TIMESTAMP] Free: %6d KB | Min: %6d KB | Used: %3d%% | %s" \
                $((FREEHEAP / 1024)) \
                $((MINFREE / 1024)) \
                $PERCENT \
                "$STATUS"
        else
            printf "\r[%s] Parsing error..." "$TIMESTAMP"
        fi
    else
        printf "\r[%s] Connection error..." "$(date '+%H:%M:%S')"
    fi

    sleep 2
done
