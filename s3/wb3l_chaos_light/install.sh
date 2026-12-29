#!/usr/bin/env bash
set -euo pipefail

# Chaos Light Installer (Linux / macOS)
# Supports: WB3L (BK7231T / LibreTiny) & ESP32 (if present) via Wi-Fi OTA or USB Serial

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_IP="192.168.1.3"

bold() { printf "\033[1m%s\033[0m\n" "$*"; }
info() { printf "\033[36m[INFO]\033[0m %s\n" "$*"; }
ok()   { printf "\033[32m[ OK ]\033[0m %s\n" "$*"; }
warn() { printf "\033[33m[WARN]\033[0m %s\n" "$*"; }
err()  { printf "\033[31m[ERR ]\033[0m %s\n" "$*" >&2; exit 1; }

find_pio() {
  if command -v pio >/dev/null 2>&1; then
    echo "pio"
  elif [ -x "$HOME/.local/bin/pio" ]; then
    echo "$HOME/.local/bin/pio"
  else
    echo ""
  fi
}

ensure_pio() {
  local pio_bin
  pio_bin="$(find_pio)"
  if [ -n "$pio_bin" ]; then
    echo "$pio_bin"
    return
  fi
  warn "PlatformIO ('pio') not found. Installing via pipx or pip..."
  if command -v pipx >/dev/null 2>&1; then
    pipx install platformio >&2
  elif command -v python3 >/dev/null 2>&1; then
    python3 -m pip install --user platformio >&2
  else
    err "python3 not found. Please install Python 3 first."
  fi
  pio_bin="$(find_pio)"
  [ -n "$pio_bin" ] || err "PlatformIO install failed. Add ~/.local/bin to PATH and retry."
  echo "$pio_bin"
}

rebuild_web_ui() {
  local project_dir="$1"
  if [ -f "$project_dir/web_ui.html" ] && [ -d "$project_dir/include" ] && command -v python3 >/dev/null 2>&1; then
    info "Packing web_ui.html -> include/web_ui_gz.h ..."
    python3 - "$project_dir" <<'PY'
import gzip, pathlib, sys
root = pathlib.Path(sys.argv[1])
html = (root / "web_ui.html").read_text("utf-8")
gz = gzip.compress(html.encode("utf-8"), compresslevel=9, mtime=0)
lines = [
    "#pragma once",
    "#include <pgmspace.h>",
    f"const uint32_t web_ui_gz_len = {len(gz)};",
    "const uint8_t web_ui_gz[] PROGMEM = {"
]
for i in range(0, len(gz), 16):
    lines.append("  " + ", ".join(f"0x{b:02x}" for b in gz[i:i+16]) + ",")
lines.append("};")
(root / "include/web_ui_gz.h").write_text("\n".join(lines) + "\n", "utf-8")
print(f"Packed web_ui_gz.h ({len(gz)} bytes)")
PY
  fi
}

bold "=== Chaos Light Installer (Linux / macOS) ==="
echo
echo "Select target board:"
echo "  1) WB3L (BK7231T / LibreTiny)"
echo "  2) ESP32 (c3_light_studio)"
read -r -p "Choice [1]: " TARGET_CHOICE
TARGET_CHOICE="${TARGET_CHOICE:-1}"

if [ "$TARGET_CHOICE" = "1" ]; then
  PROJECT_DIR="$SCRIPT_DIR"
  if [ ! -f "$PROJECT_DIR/platformio.ini" ] && [ -d "$SCRIPT_DIR/wb3l" ]; then
    PROJECT_DIR="$SCRIPT_DIR/wb3l"
  fi
  [ -f "$PROJECT_DIR/platformio.ini" ] || err "WB3L platformio.ini not found in $PROJECT_DIR"
  BOARD="wb3l"
elif [ "$TARGET_CHOICE" = "2" ]; then
  if [ -d "$SCRIPT_DIR/esp32" ]; then
    PROJECT_DIR="$SCRIPT_DIR/esp32"
  elif [ -d "$SCRIPT_DIR/../../c3-mini/c3_light_studio" ]; then
    PROJECT_DIR="$(cd "$SCRIPT_DIR/../../c3-mini/c3_light_studio" && pwd)"
  else
    read -r -p "Enter path to ESP32 Chaos Light folder: " PROJECT_DIR
  fi
  [ -d "$PROJECT_DIR" ] || err "ESP32 directory not found: $PROJECT_DIR"
  BOARD="esp32"
else
  err "Invalid choice."
fi

echo
echo "Select flash method:"
echo "  1) Wi-Fi OTA (no USB cable)"
echo "  2) USB Serial"
echo "  3) Build only (no flash)"
read -r -p "Choice [1]: " MODE_CHOICE
MODE_CHOICE="${MODE_CHOICE:-1}"

if [ "$BOARD" = "wb3l" ]; then
  PIO_BIN="$(ensure_pio)"
  rebuild_web_ui "$PROJECT_DIR"
  info "Building WB3L firmware with $PIO_BIN ..."
  "$PIO_BIN" run -d "$PROJECT_DIR"
  UF2_PATH="$PROJECT_DIR/.pio/build/wb3l/firmware.uf2"
  [ -f "$UF2_PATH" ] || err "Build succeeded but firmware.uf2 missing at $UF2_PATH"
  ok "Built: $UF2_PATH"

  if [ "$MODE_CHOICE" = "1" ]; then
    read -r -p "WB3L IP address [$DEFAULT_IP]: " DEV_IP
    DEV_IP="${DEV_IP:-$DEFAULT_IP}"
    info "Uploading $UF2_PATH -> http://$DEV_IP/update ..."
    command -v curl >/dev/null 2>&1 || err "curl is required for OTA upload."
    RESP="$(curl --noproxy '*' -sS -w "\n%{http_code}" --max-time 120 -F "update=@$UF2_PATH" "http://$DEV_IP/update")"
    CODE="$(echo "$RESP" | tail -n1)"
    BODY="$(echo "$RESP" | sed '$d')"
    echo "$BODY"
    [ "$CODE" = "200" ] || err "OTA upload failed (HTTP $CODE)."
    ok "OTA succeeded! WB3L is rebooting. Open http://$DEV_IP/ in ~10 seconds."
  elif [ "$MODE_CHOICE" = "2" ]; then
    read -r -p "Serial port [/dev/ttyACM0]: " SER_PORT
    SER_PORT="${SER_PORT:-/dev/ttyACM0}"
    if command -v ltchiptool >/dev/null 2>&1; then
      LT_BIN="ltchiptool"
    elif [ -x "$SCRIPT_DIR/../c3_uart_bridge/.venv/bin/ltchiptool" ]; then
      LT_BIN="$SCRIPT_DIR/../c3_uart_bridge/.venv/bin/ltchiptool"
    else
      err "ltchiptool not found. Install via: pip install ltchiptool"
    fi
    info "Flashing via ltchiptool (tap CEN when prompted) ..."
    "$LT_BIN" flash write -d "$SER_PORT" -B 115200 -b 115200 "$UF2_PATH"
    ok "USB flash complete! Tap CEN once to boot."
  else
    ok "Build complete (skipping flash)."
  fi
else
  # ESP32 path
  if [ -f "$PROJECT_DIR/platformio.ini" ]; then
    PIO_BIN="$(ensure_pio)"
    info "Building ESP32 project with PlatformIO ..."
    if [ "$MODE_CHOICE" = "2" ]; then
      read -r -p "Serial port [/dev/ttyUSB0]: " SER_PORT
      SER_PORT="${SER_PORT:-/dev/ttyUSB0}"
      "$PIO_BIN" run -d "$PROJECT_DIR" -t upload --upload-port "$SER_PORT"
    else
      "$PIO_BIN" run -d "$PROJECT_DIR"
    fi
    ok "ESP32 PlatformIO step done."
  else
    warn "Arduino sketch detected ($PROJECT_DIR)."
    if command -v arduino-cli >/dev/null 2>&1; then
      read -r -p "FQBN [esp32:esp32:esp32]: " FQBN
      FQBN="${FQBN:-esp32:esp32:esp32}"
      info "Compiling with arduino-cli ..."
      arduino-cli compile --fqbn "$FQBN" --export-binaries "$PROJECT_DIR"
      if [ "$MODE_CHOICE" = "2" ]; then
        read -r -p "Serial port [/dev/ttyUSB0]: " SER_PORT
        SER_PORT="${SER_PORT:-/dev/ttyUSB0}"
        arduino-cli upload -p "$SER_PORT" --fqbn "$FQBN" "$PROJECT_DIR"
      elif [ "$MODE_CHOICE" = "1" ]; then
        BIN_PATH="$(find "$PROJECT_DIR/build" -name "*.ino.bin" | head -n1 || true)"
        [ -n "$BIN_PATH" ] || err "Compiled .ino.bin not found in $PROJECT_DIR/build"
        read -r -p "ESP32 IP address [192.168.1.36]: " ESP_IP
        ESP_IP="${ESP_IP:-192.168.1.36}"
        curl --noproxy '*' -sS --max-time 120 -F "update=@$BIN_PATH" "http://$ESP_IP/update"
        echo
        ok "ESP32 OTA upload complete!"
      fi
    else
      err "Install arduino-cli or open $PROJECT_DIR in Arduino IDE."
    fi
  fi
fi
