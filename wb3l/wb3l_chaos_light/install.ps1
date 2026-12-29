# Chaos Light Installer (Windows PowerShell)
# Supports: WB3L (BK7231T / LibreTiny) & ESP32 via Wi-Fi OTA or USB Serial

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$DefaultIp = "192.168.1.3"

function Write-Info($msg) { Write-Host "[INFO] $msg" -ForegroundColor Cyan }
function Write-Ok($msg)   { Write-Host "[ OK ] $msg" -ForegroundColor Green }
function Write-Warn($msg) { Write-Host "[WARN] $msg" -ForegroundColor Yellow }

function Find-Pio {
    $cmd = Get-Command pio -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $localPio = Join-Path $env:USERPROFILE ".platformio\penv\Scripts\pio.exe"
    if (Test-Path $localPio) { return $localPio }
    return $null
}

function Ensure-Pio {
    $pio = Find-Pio
    if ($pio) { return $pio }
    Write-Warn "PlatformIO ('pio') not found. Installing via pip..."
    $py = Get-Command python -ErrorAction SilentlyContinue
    if (-not $py) { throw "Python 3 not found. Install Python 3 from python.org and check 'Add to PATH'." }
    & $py.Source -m pip install --user platformio
    $pio = Find-Pio
    if (-not $pio) { throw "PlatformIO install finished but 'pio' wasn't found. Restart PowerShell and retry." }
    return $pio
}

function Rebuild-WebUi($projectDir) {
    $htmlPath = Join-Path $projectDir "web_ui.html"
    $incDir = Join-Path $projectDir "include"
    $py = Get-Command python -ErrorAction SilentlyContinue
    if ((Test-Path $htmlPath) -and (Test-Path $incDir) -and $py) {
        Write-Info "Packing web_ui.html -> include\web_ui_gz.h ..."
        $pyCode = @"
import gzip, pathlib, sys
root = pathlib.Path(sys.argv[1])
html = (root / 'web_ui.html').read_text('utf-8')
gz = gzip.compress(html.encode('utf-8'), compresslevel=9, mtime=0)
lines = ['#pragma once', '#include <pgmspace.h>', f'const uint32_t web_ui_gz_len = {len(gz)};', 'const uint8_t web_ui_gz[] PROGMEM = {']
for i in range(0, len(gz), 16):
    lines.append('  ' + ', '.join(f'0x{b:02x}' for b in gz[i:i+16]) + ',')
lines.append('};')
(root / 'include/web_ui_gz.h').write_text('\n'.join(lines) + '\n', 'utf-8')
print(f'Packed web_ui_gz.h ({len(gz)} bytes)')
"@
        & $py.Source -c $pyCode $projectDir
    }
}

Write-Host "=== Chaos Light Installer (Windows) ===" -ForegroundColor White
Write-Host ""
Write-Host "Select target board:"
Write-Host "  1) WB3L (BK7231T / LibreTiny)"
Write-Host "  2) ESP32 (c3_light_studio)"
$targetChoice = Read-Host "Choice [1]"
if ([string]::IsNullOrWhiteSpace($targetChoice)) { $targetChoice = "1" }

if ($targetChoice -eq "1") {
    $projectDir = $ScriptDir
    if (-not (Test-Path (Join-Path $projectDir "platformio.ini")) -and (Test-Path (Join-Path $ScriptDir "wb3l"))) {
        $projectDir = Join-Path $ScriptDir "wb3l"
    }
    if (-not (Test-Path (Join-Path $projectDir "platformio.ini"))) {
        throw "WB3L platformio.ini not found in $projectDir"
    }
    $board = "wb3l"
} elseif ($targetChoice -eq "2") {
    $cand1 = Join-Path $ScriptDir "esp32"
    $cand2 = Join-Path $ScriptDir "..\..\c3-mini\c3_light_studio"
    if (Test-Path $cand1) { $projectDir = (Resolve-Path $cand1).Path }
    elseif (Test-Path $cand2) { $projectDir = (Resolve-Path $cand2).Path }
    else { $projectDir = Read-Host "Enter path to ESP32 Chaos Light folder" }
    if (-not (Test-Path $projectDir)) { throw "ESP32 directory not found: $projectDir" }
    $board = "esp32"
} else {
    throw "Invalid choice."
}

Write-Host ""
Write-Host "Select flash method:"
Write-Host "  1) Wi-Fi OTA (no USB cable)"
Write-Host "  2) USB Serial"
Write-Host "  3) Build only (no flash)"
$modeChoice = Read-Host "Choice [1]"
if ([string]::IsNullOrWhiteSpace($modeChoice)) { $modeChoice = "1" }

if ($board -eq "wb3l") {
    $pio = Ensure-Pio
    Rebuild-WebUi $projectDir
    Write-Info "Building WB3L firmware..."
    & $pio run -d $projectDir
    $uf2 = Join-Path $projectDir ".pio\build\wb3l\firmware.uf2"
    if (-not (Test-Path $uf2)) { throw "firmware.uf2 missing at $uf2" }
    Write-Ok "Built: $uf2"

    if ($modeChoice -eq "1") {
        $devIp = Read-Host "WB3L IP address [$DefaultIp]"
        if ([string]::IsNullOrWhiteSpace($devIp)) { $devIp = $DefaultIp }
        Write-Info "Uploading $uf2 -> http://$devIp/update ..."
        & curl.exe --noproxy "*" -sS --max-time 120 -F "update=@$uf2" "http://$devIp/update"
        Write-Host ""
        if ($LASTEXITCODE -ne 0) { throw "OTA upload failed." }
        Write-Ok "OTA complete! Open http://$devIp/ in ~10 seconds."
    } elseif ($modeChoice -eq "2") {
        $port = Read-Host "COM port (e.g. COM3)"
        $lt = Get-Command ltchiptool -ErrorAction SilentlyContinue
        if (-not $lt) { throw "ltchiptool not found. Install via: pip install ltchiptool" }
        Write-Info "Flashing via ltchiptool (tap CEN when prompted)..."
        & $lt.Source flash write -d $port -B 115200 -b 115200 $uf2
        Write-Ok "USB flash complete! Tap CEN once to boot."
    } else {
        Write-Ok "Build complete (skipping flash)."
    }
} else {
    if (Test-Path (Join-Path $projectDir "platformio.ini")) {
        $pio = Ensure-Pio
        if ($modeChoice -eq "2") {
            $port = Read-Host "COM port (e.g. COM3)"
            & $pio run -d $projectDir -t upload --upload-port $port
        } else {
            & $pio run -d $projectDir
        }
        Write-Ok "ESP32 PlatformIO step done."
    } else {
        $acli = Get-Command arduino-cli -ErrorAction SilentlyContinue
        if (-not $acli) { throw "Install arduino-cli or open $projectDir in Arduino IDE." }
        $fqbn = Read-Host "FQBN [esp32:esp32:esp32]"
        if ([string]::IsNullOrWhiteSpace($fqbn)) { $fqbn = "esp32:esp32:esp32" }
        & $acli.Source compile --fqbn $fqbn --export-binaries $projectDir
        if ($modeChoice -eq "2") {
            $port = Read-Host "COM port (e.g. COM3)"
            & $acli.Source upload -p $port --fqbn $fqbn $projectDir
        } elseif ($modeChoice -eq "1") {
            $bin = Get-ChildItem -Path (Join-Path $projectDir "build") -Recurse -Filter "*.ino.bin" | Select-Object -First 1
            if (-not $bin) { throw "Compiled .ino.bin not found." }
            $espIp = Read-Host "ESP32 IP address [192.168.1.36]"
            if ([string]::IsNullOrWhiteSpace($espIp)) { $espIp = "192.168.1.36" }
            & curl.exe --noproxy "*" -sS --max-time 120 -F "update=@$($bin.FullName)" "http://$espIp/update"
            Write-Host ""
            Write-Ok "ESP32 OTA upload complete!"
        }
    }
}
