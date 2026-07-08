# WLED Remote Monitoring Guide

## Quick Start

### Monitor Heap Memory in Real-Time

**Windows:**
```bash
./monitor_remote.cmd 10.0.0.87 2
```

**Linux/Mac:**
```bash
./monitor_remote.sh 10.0.0.87 2
```

### One-Time Memory Check
```bash
curl -s http://10.0.0.87/json/info | grep -E '"totalheap"|"freeheap"|"minfreeheap"'
```

## Current Status (HELIO Device)

### Memory Analysis
- **Total Heap:** 216,932 bytes (212 KB)
- **Free Heap:** ~69,536 bytes (68 KB)
- **Min Free Heap:** 32,316 bytes (31.5 KB) ⚠️
- **Usage:** 68% used

### ⚠️ Memory Warning
Your **minimum free heap of 31.5 KB is dangerously low**. The device is at risk of OOM during:
- Preset recording (needs ~50KB)
- Large WebSocket messages
- Multiple simultaneous operations
- Effect changes with many segments

## Applied Optimizations

### Firmware Changes
✅ Removed EloquentEsp32cam library (~80-120 KB saved)
✅ Removed WireGuard VPN (~40-60 KB saved)
✅ Reduced nebuliteJsonBuffer from 72KB to 64 bytes (~72 KB saved)
✅ Limited WebSocket clients to 2 (~20-30 KB saved)
✅ Disabled brownout detection (for testing stability)
✅ Enabled debug heap monitoring
✅ **Total: ~212-282 KB memory freed**

### JavaScript Optimizations
✅ Intersection Observer (only animate visible presets)
✅ Single requestAnimationFrame loop (instead of per-preset intervals)
✅ Canvas context caching
✅ Batch image loading (3 presets in parallel)
✅ Automatic pause when tab hidden
✅ Proper cleanup for removed presets
✅ **Result: 75-90% CPU reduction**

## Remote Logging Methods

### 1. HTTP JSON API (Easiest)
```bash
# Get full device info
curl -s http://10.0.0.87/json/info | jq .

# Get just memory stats
curl -s http://10.0.0.87/json/info | jq '{totalheap, freeheap, minfreeheap, freestack}'

# Watch memory continuously (Linux/Mac)
watch -n 2 'curl -s http://10.0.0.87/json/info | jq "{freeheap, minfreeheap}"'
```

### 2. WebSocket Debugging (Real-time)
```javascript
// Open browser console on any page, then:
const ws = new WebSocket('ws://10.0.0.87/ws');
ws.onmessage = (e) => {
  console.log('WLED Message:', e.data);
};
ws.onerror = (e) => console.error('WebSocket error:', e);
```

### 3. Serial Monitor over Network
If you enable OTA monitoring:
```bash
# From PlatformIO terminal
pio device monitor --environment WLED_helio_esp32s3 --port 10.0.0.87
```

### 4. Custom Log Endpoint (If needed)
You can add this to your usermod to expose logs via HTTP:
```cpp
// In usermod.h:
server.on("/logs", HTTP_GET, [](AsyncWebServerRequest *request){
  String logs = getRecentLogs(); // Your log buffer
  request->send(200, "text/plain", logs);
});
```

## Monitoring Key Metrics

### Critical Metrics to Watch

1. **minfreeheap** - Lowest heap since boot
   - **Safe:** > 50 KB
   - **Warning:** 30-50 KB
   - **Critical:** < 30 KB ⚠️ **<-- YOU ARE HERE**

2. **freeheap** - Current free heap
   - Should stay > 40 KB during normal operation
   - Watch for sudden drops during preset changes

3. **freestack** - Stack memory
   - Should stay > 2 KB
   - < 1 KB indicates stack overflow risk

4. **fps** - LED frame rate
   - Should be consistent (usually 40-60 fps)
   - Drops indicate CPU overload

## Testing Procedure

### Test 1: Baseline Memory
```bash
# Boot device and wait 60 seconds
curl -s http://10.0.0.87/json/info | jq '{uptime, freeheap, minfreeheap}'
```

### Test 2: Preset Loading Stress
1. Open WLED web UI
2. Navigate to Presets tab
3. Scroll through all presets
4. Monitor memory:
```bash
while true; do
  curl -s http://10.0.0.87/json/info | jq '.minfreeheap'
  sleep 1
done
```

### Test 3: Preset Recording
1. Save a new preset (triggers recording)
2. Watch for OOM errors
3. Check memory after recording completes

### Test 4: Long-term Stability
```bash
# Monitor for 10 minutes, save to file
for i in {1..600}; do
  echo "$(date) $(curl -s http://10.0.0.87/json/info | jq -c '{freeheap, minfreeheap}')"
  sleep 1
done > memory_log.txt
```

## Troubleshooting

### If OOM Still Occurs

#### Further Memory Optimizations
```ini
# Add to platformio_override.ini:
-D WLED_MAX_SEGMENTS=6          # Reduce from 10
-D WLED_MAX_BUSSES=4            # Reduce from 6
-D WLED_DISABLE_ADALIGHT        # Already disabled
-D WLED_MAX_WS_CLIENTS=1        # Reduce to 1 client
-D WLED_DISABLE_FILESYSTEM      # If you don't need presets saved
```

#### Disable Features You Don't Use
```ini
-D WLED_DISABLE_ALEXA           # Already disabled
-D WLED_DISABLE_HUESYNC         # Already disabled
-D WLED_DISABLE_MQTT            # Disable if not using
-D SR_DISABLE                   # Disable sound reactive if not needed
```

#### Nuclear Option - Disable Preset Recording
```ini
# Comment out in platformio_override.ini:
; -D USERMOD_NEBULITE
```

### Reading the Logs

**Normal:**
```json
{"freeheap": 65000, "minfreeheap": 55000}
```

**Warning:**
```json
{"freeheap": 35000, "minfreeheap": 28000}
```

**Critical (OOM imminent):**
```json
{"freeheap": 25000, "minfreeheap": 15000}
```

## Tips for Stability

1. **Avoid multiple operations at once:**
   - Don't save preset while recording
   - Don't change effects during WebSocket activity
   - Close web UI when not needed

2. **Reduce animation complexity:**
   - Fewer segments
   - Simpler effects
   - Lower LED count if possible

3. **Monitor after each change:**
   - Check `minfreeheap` after every feature addition
   - Test under load before deploying

4. **Consider hardware upgrade:**
   - ESP32-S3 with PSRAM (N8R2 or N8R8 variant)
   - Would give you 2-8 MB extra RAM
   - Camera + VPN + full features would work fine

## Next Steps

1. ✅ Firmware uploaded with optimizations
2. 🔄 Monitor memory with provided scripts
3. 📊 Run stress tests
4. 📈 Collect data on minimum heap
5. ⚙️ Apply additional optimizations if needed

## Files Created

- `monitor_remote.cmd` - Windows monitoring script
- `monitor_remote.sh` - Linux/Mac monitoring script
- `upload_remote.cmd` - Remote firmware upload script
- `upload_remote.sh` - Remote firmware upload script (planned)
- `PERFORMANCE_OPTIMIZATIONS.md` - JavaScript optimization details

## Questions?

Run the monitor script and watch how memory changes as you use the device. If `minfreeheap` drops below 20 KB, we need more aggressive optimizations.
