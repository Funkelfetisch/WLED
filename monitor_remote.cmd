@echo off
REM Remote log viewer for WLED devices (Windows version)

SET DEVICE_IP=%1
IF "%DEVICE_IP%"=="" SET DEVICE_IP=10.0.0.87

SET INTERVAL=%2
IF "%INTERVAL%"=="" SET INTERVAL=2

echo Monitoring WLED at %DEVICE_IP% (refresh every %INTERVAL%s)
echo Press Ctrl+C to stop
echo ==========================================

:loop
cls
echo WLED Remote Monitor - %TIME%
echo ==========================================

curl -s "http://%DEVICE_IP%/json/info" > temp_wled_info.json

if %ERRORLEVEL% EQU 0 (
    REM Parse with PowerShell for better JSON handling
    powershell -NoProfile -Command "$json = Get-Content temp_wled_info.json | ConvertFrom-Json; Write-Host 'Device:' $json.name; Write-Host 'Version:' $json.ver; Write-Host 'Release:' $json.rel; Write-Host 'Uptime:' $json.uptime 'seconds'; Write-Host ''; Write-Host '=== MEMORY INFO ==='; Write-Host 'Total Heap:' ([int]$json.totalheap).ToString('N0') 'bytes'; Write-Host 'Free Heap:' ([int]$json.freeheap).ToString('N0') 'bytes'; Write-Host 'Min Free Heap:' ([int]$json.minfreeheap).ToString('N0') 'bytes'; Write-Host 'Free Stack:' ([int]$json.freestack).ToString('N0') 'bytes'; $used = $json.totalheap - $json.freeheap; $pct = ($used / $json.totalheap) * 100; Write-Host ('Heap Usage: {0:F1}%% ({1:N0} / {2:N0} bytes)' -f $pct, $used, $json.totalheap); Write-Host ''; Write-Host '=== SYSTEM INFO ==='; Write-Host 'LEDs:' $json.leds.count; Write-Host 'FPS:' $json.leds.fps; Write-Host 'Power:' $json.leds.pwr 'mA'; Write-Host 'WiFi RSSI:' $json.wifi.rssi 'dBm'; Write-Host 'WiFi Signal:' $json.wifi.signal'%%'"
    del temp_wled_info.json
) else (
    echo ERROR: Cannot connect to device at %DEVICE_IP%
)

timeout /t %INTERVAL% /nobreak >nul
goto loop
