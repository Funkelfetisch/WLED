@echo off
REM Remote OTA upload script for WLED devices

SET DEVICE_IP=10.0.0.87
SET ENV=WLED_helio_esp32s3

REM Override with command line arguments if provided
IF NOT "%1"=="" SET DEVICE_IP=%1
IF NOT "%2"=="" SET ENV=%2

REM Try release folder first (merged binary), then firmware folder
SET FIRMWARE_FILE=build_output\release\WLEDMM_14.5.1-dev_%ENV%.bin

IF NOT EXIST "%FIRMWARE_FILE%" (
    SET FIRMWARE_FILE=build_output\firmware\%ENV%.bin
)

IF NOT EXIST "%FIRMWARE_FILE%" (
    echo Firmware file not found in release or firmware folders
    echo Looking for: build_output\release\WLEDMM_14.5.1-dev_%ENV%.bin
    echo         or: build_output\firmware\%ENV%.bin
    exit /b 1
)

echo Uploading %FIRMWARE_FILE% to %DEVICE_IP%...
echo.

curl -v -F "update=@%FIRMWARE_FILE%" http://%DEVICE_IP%/update

IF %ERRORLEVEL% EQU 0 (
    echo.
    echo Upload successful! Device is rebooting...
    echo Wait ~10 seconds, then check: http://%DEVICE_IP%
) ELSE (
    echo.
    echo Upload failed. Check if device is reachable:
    echo    ping %DEVICE_IP%
)
