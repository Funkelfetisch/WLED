# Agent Notes

## HELIO / WLED State

- Prefer `D:\git\wled` as the working WLED checkout. It is the healthy git repository.
- `C:\users\veit\git\wled` was checked and matched `origin/helio-conflict` at `68415753` file-for-file, but its `.git` object database is broken. Treat it as a snapshot, not a repo to work from.
- The active HELIO prep branch is `helio-usb-optimizations`.
- Commit `a40a1e310` adds the current HELIO optimization work and USB flashing helper. It is present as `origin/helio-usb-optimizations`.
- `origin` is `git@github.com:Funkelfetisch/WLED.git`.

## HELIO Firmware / Flashing

- The USB first-flash helper lives at `tools/flash_helio_usb.ps1`.
- The helper flashes ESP32-S3 controllers sequentially over USB using `esptool`.
- It defaults to the full merged image at `build_output\NEBULITE\helio1\merged-firmware.bin`.
- `build_output/` is ignored by git. If moving to another machine, make sure that merged image exists there too, or pass `-Image C:\path\to\merged-firmware.bin`.
- The known merged image from this checkout is `8323072` bytes and was built as HELIO 1.5.
- Run from the WLED repo root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\flash_helio_usb.ps1
```

- For an explicit port dry run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\flash_helio_usb.ps1 -DryRun -Count 1 -Ports COM3
```

- For virgin controllers, the script erases flash and writes the merged image at `0x0` using:
  `--chip esp32s3 --flash_size 8MB --flash_mode dio --flash_freq 80m`.
- If `esptool` is missing, the helper installs it into `%LOCALAPPDATA%\HelioFlashTools\venv`.

## Network Devices Observed

- `10.0.0.87` is the live HELIO device seen during prep. It reported `HELIO_1.5`, ESP32-S3, 310 LEDs, and healthy heap at the time.
- `10.0.0.70` and `10.0.0.127` were visible WLED nodes, but they did not look like HELIO controllers. Do not OTA-flash HELIO firmware to them without reconfirming the hardware.

## Build / Tooling Notes

- `platformio` was not available on PATH in the Codex shell used for prep. Existing build artifacts were used.
- The helper is for USB flashing only. OTA helpers also exist on the optimization branch, but virgin controllers need USB first-flash.
- Avoid committing `build_output/`, `.pio/`, `node_modules/`, local flash-tool venvs, `__pycache__/`, `nul`, or leftover `usermods/wireguard/` files unless explicitly requested.

## Optimization Caveat

- The local optimization work includes memory and frontend animation improvements.
- Some older AI attempts touched hardware-adjacent flags such as I2S/RMT behavior, WiFi power, debug, and brownout settings. Treat those as experimental if investigating glitches; the user suspects the remaining glitch is hardware.
