param(
    [string]$Image = "",
    [int]$Count = 2,
    [string[]]$Ports = @(),
    [int]$Baud = 921600,
    [switch]$NoErase,
    [switch]$ListPorts,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

function Get-RepoRoot {
    $root = Split-Path -Parent $PSScriptRoot
    if (Test-Path (Join-Path $root "platformio.ini")) {
        return $root
    }
    throw "Could not find WLED repo root next to tools directory."
}

function Get-DefaultImage {
    $root = Get-RepoRoot
    return Join-Path $root "build_output\NEBULITE\helio1\merged-firmware.bin"
}

function Get-SerialPorts {
    $portNames = @()
    try {
        $portNames += [System.IO.Ports.SerialPort]::GetPortNames()
    } catch {}

    $wmi = @()
    try {
        $wmi = Get-CimInstance Win32_SerialPort | ForEach-Object {
            [pscustomobject]@{
                Port = $_.DeviceID
                Name = $_.Name
                Manufacturer = $_.Manufacturer
            }
        }
    } catch {}

    foreach ($name in $portNames | Sort-Object -Unique) {
        $match = $wmi | Where-Object { $_.Port -eq $name } | Select-Object -First 1
        if ($match) {
            $match
        } else {
            [pscustomobject]@{ Port = $name; Name = ""; Manufacturer = "" }
        }
    }
}

function Show-Ports {
    $ports = @(Get-SerialPorts)
    if ($ports.Count -eq 0) {
        Write-Host "No COM ports visible."
    } else {
        $ports | Format-Table -AutoSize
    }
}

function Find-Python {
    foreach ($candidate in @("python", "py")) {
        $cmd = Get-Command $candidate -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
    }
    throw "Python was not found on PATH. Install Python or run this from a shell where python is available."
}

function Test-Esptool($pythonExe) {
    $previousPreference = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        & $pythonExe -m esptool version > $null 2> $null
        return ($LASTEXITCODE -eq 0)
    } catch {
        return $false
    } finally {
        $ErrorActionPreference = $previousPreference
    }
}

function Get-ToolRoot {
    if ($env:LOCALAPPDATA) {
        return Join-Path $env:LOCALAPPDATA "HelioFlashTools"
    }
    return Join-Path (Get-RepoRoot) ".helio-flash-tools"
}

function Get-EsptoolPython {
    $pythonExe = Find-Python
    if (Test-Esptool $pythonExe) { return $pythonExe }

    $toolRoot = Get-ToolRoot
    $venv = Join-Path $toolRoot "venv"
    $venvPython = Join-Path $venv "Scripts\python.exe"

    if (-not (Test-Path $venvPython)) {
        Write-Host "esptool is not installed; creating local tool venv at $venv"
        New-Item -ItemType Directory -Force -Path $toolRoot | Out-Null
        & $pythonExe -m venv $venv
    }

    if (-not (Test-Esptool $venvPython)) {
        Write-Host "Installing esptool into local tool venv..."
        & $venvPython -m pip install --upgrade pip esptool 2>&1 | ForEach-Object { Write-Host $_ }
        if ($LASTEXITCODE -ne 0) { throw "Failed to install esptool." }
    }

    return $venvPython
}

function Pick-Port($index) {
    if ($Ports.Count -ge $index -and $Ports[$index - 1]) {
        return $Ports[$index - 1]
    }

    Write-Host ""
    Write-Host "Plug in controller #$index, put it in bootloader mode if your board requires BOOT, then press Enter."
    [void](Read-Host)

    $ports = @(Get-SerialPorts)
    if ($ports.Count -eq 1) {
        Write-Host "Using $($ports[0].Port) ($($ports[0].Name))"
        return $ports[0].Port
    }

    Show-Ports
    if ($ports.Count -eq 0) {
        throw "No serial port found. Check USB cable/driver and bootloader mode."
    }
    throw "Multiple COM ports found. Rerun with -Ports COMx,COMy or unplug other serial devices."
}

function Run-Esptool($pythonExe, [string[]]$EsptoolArgs) {
    Write-Host "python -m esptool $($EsptoolArgs -join ' ')"
    if ($DryRun) { return }
    & $pythonExe -m esptool @EsptoolArgs
    if ($LASTEXITCODE -ne 0) {
        throw "esptool failed with exit code $LASTEXITCODE"
    }
}

if ([string]::IsNullOrWhiteSpace($Image)) {
    $Image = Get-DefaultImage
}

if ($ListPorts) {
    Show-Ports
    exit 0
}

if (-not (Test-Path $Image)) {
    throw "Image not found: $Image. Build WLED_helio_esp32s3 first or pass -Image C:\path\to\merged-firmware.bin."
}

$imageInfo = Get-Item $Image
if ($imageInfo.Length -lt 8000000) {
    Write-Warning "Image is smaller than a full flash image. For virgin USB flashing, merged-firmware.bin is expected."
}

Write-Host "HELIO USB first-flash"
Write-Host "Image: $($imageInfo.FullName)"
Write-Host "Size:  $($imageInfo.Length) bytes"
Write-Host "Count: $Count"
Write-Host ""

$python = Get-EsptoolPython
Write-Host "Using esptool via: $python"

for ($i = 1; $i -le $Count; $i++) {
    $port = Pick-Port $i
    Write-Host ""
    Write-Host "=== Flashing controller #$i on $port ==="

    if (-not $NoErase) {
        Run-Esptool $python @(
            "--chip", "esp32s3",
            "--port", $port,
            "--baud", "$Baud",
            "--before", "default_reset",
            "--after", "hard_reset",
            "erase_flash"
        )
    }

    Run-Esptool $python @(
        "--chip", "esp32s3",
        "--port", $port,
        "--baud", "$Baud",
        "--before", "default_reset",
        "--after", "hard_reset",
        "write_flash",
        "--flash_size", "8MB",
        "--flash_mode", "dio",
        "--flash_freq", "80m",
        "-z",
        "0x0", $imageInfo.FullName
    )

    Write-Host "Controller #$i flashed. Unplug it before continuing to the next one."
}

Write-Host ""
Write-Host "Done. Each controller should boot as HELIO after reset."
