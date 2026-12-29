# ESP32-C3 Mini USB-to-UART Bridge (`c3_uart_bridge`)

Lightweight USB-CDC to Hardware UART passthrough firmware turning an **ESP32-C3 Mini / SuperMini** into a 3.3V USB-to-UART programmer for **BK7231T / WB3L** modules (using `ltchiptool` / `bk7231tools`).

---

## 1. Why This Bridge Works Differently on ESP32-C3

Most ESP32-C3 Mini / SuperMini boards have **no external CH340/CP2102 chip**—the USB-C port connects directly to the C3's internal **USB-Serial/JTAG (`HWCDC`)** peripheral (`GPIO18` / `GPIO19`). Because of this:

1. **You cannot bypass the C3 by holding `EN` to `GND`:** The C3 CPU must run firmware to shuttle bytes between USB (`Serial`) and a hardware UART (`TargetSerial`).
2. **Baud rate MUST be locked to `115200` on the host (`-B 115200 -b 115200`):** The ESP32-C3's hardware USB-Serial/JTAG controller discards `SET_LINE_CODING` baud-rate changes sent by the PC. Normally, `ltchiptool` links at `115200` and then jumps to `921600`, which breaks sync because `TargetSerial` remains at `115200`. Locking both linking (`-B`) and flashing (`-b`) to `115200` keeps both sides synchronized.
3. **Large ring buffers are required for 4 KB flash bursts:** `HWCDC` defaults to a **256-byte RX queue**, which overflows when `ltchiptool` sends a 4,100-byte `BkFlashWrite4KCmnd` packet over USB. [src/main.cpp](src/main.cpp) expands buffers and uses non-blocking chunked transfers:
   - `Serial.setRxBufferSize(16384)` / `Serial.setTxBufferSize(8192)`
   - `TargetSerial.setRxBufferSize(8192)` / `TargetSerial.setTxBufferSize(16384)`
   - 256-byte chunked reads gated by `TargetSerial.availableForWrite()`.

---

## 2. Wiring (ESP32-C3 ↔ WB3L)

`GPIO6` and `GPIO7` are used to avoid ESP32-C3 strapping pins (`GPIO2`, `GPIO8`, `GPIO9`) and `UART0` (`GPIO20`/`GPIO21`) ROM boot-log noise.

| ESP32-C3 Mini | WB3L Pin | Function |
| :--- | :--- | :--- |
| **`GPIO 6`** (RX) | **`P11`** (`TX1`) | WB3L → PC |
| **`GPIO 7`** (TX) | **`P10`** (`RX1`) | PC → WB3L |
| **`GND`** | **`GND`** | Common ground |
| **`3V3`** | **`3V3`** | 3.3V power (use external 3.3V if brownouts occur during flash write) |
| **`GND` (push button)** | **`CEN`** | Press once (~0.5s) while `ltchiptool` says `Connecting...` |

---

## 3. Build & Upload Bridge to ESP32-C3

Target board configuration in [platformio.ini](platformio.ini):
- `board = esp32-c3-devkitm-1`
- `-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1`
- `upload_port = /dev/ttyACM0`

```bash
pio run -d /home/chaos/coding/esp32/s3/c3_uart_bridge -t upload
```

---

## 4. `ltchiptool` Environment & Commands

A Python virtual environment (`.venv`) with `ltchiptool` and `bk7231tools` (pinned in [requirements.txt](requirements.txt)) is installed in this directory:

```bash
# Recreate venv if needed
python3 -m venv /home/chaos/coding/esp32/s3/c3_uart_bridge/.venv
/home/chaos/coding/esp32/s3/c3_uart_bridge/.venv/bin/pip install -r /home/chaos/coding/esp32/s3/c3_uart_bridge/requirements.txt

# Read (backup) WB3L flash
/home/chaos/coding/esp32/s3/c3_uart_bridge/.venv/bin/ltchiptool flash read \
  -d /dev/ttyACM0 -B 115200 -b 115200 bk7231t backup.bin

# Write UF2 firmware to WB3L
/home/chaos/coding/esp32/s3/c3_uart_bridge/.venv/bin/ltchiptool flash write \
  -d /dev/ttyACM0 -B 115200 -b 115200 firmware.uf2
```

---

## 5. Returning the ESP32-C3 Mini to Normal Use

Once you finish programming the WB3L, simply disconnect the WB3L wires from `GPIO6`/`GPIO7` and upload any normal ESP32-C3 project (such as `c3_deskhud` or `c3_light_studio`) back to `/dev/ttyACM0`.
