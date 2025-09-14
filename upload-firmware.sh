#!/bin/bash
# filepath: c:\Austausch\git\WLED\upload-firmware.sh

if [[ -z "$IP" ]]; then
    echo "Please supply device IP as an environment variable: IP=192.168.1.50"
    exit 1
fi

if [[ -z "$ENV" && -z "$PIOENV" ]]; then
    echo "No build environment specified. Please pass ENV (e.g., IP=192.168.1.50 ENV=your_env ./upload-firmware.sh) or set PIOENV in your session."
    exit 1
fi

# Use ENV if set; otherwise, use PIOENV
build_env="${ENV:-$PIOENV}"
echo "Uploading firmware from environment: ${build_env}"
curl -F "file=@.pio/build/${build_env}/firmware.bin" http://$IP/update -vvv