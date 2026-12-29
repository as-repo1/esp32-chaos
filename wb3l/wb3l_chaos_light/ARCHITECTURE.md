# Core Architecture & Future-Work Reference (`wb3l_chaos_light`)

This document describes the stripped-down, OLED-free architecture of [wb3l_chaos_light](README.md) on the **Tuya WB3L (Beken BK7231T / LibreTiny 1.14.0)**, the custom shims/drivers created for it, memory optimizations, and constraints for future changes.

---

## 1. Repository Layout

```
wb3l_chaos_light/
├── platformio.ini              # LibreTiny (1.14.0) wb3l build config & flags
├── web_ui.html                 # Editable source Web Studio UI (OLED/BLE/Touch removed)
├── wb3l_backup.bin             # 2 MiB stock flash dump (RF calibration + Tuya backup)
├── include/
│   ├── config.h                # WB3L pinout (P16/P8/P9), MAX_LEDS=60, Wi-Fi & ports
│   ├── lt_compat.h             # Pre-included macros for WebSockets ESP32 network mode
│   └── web_ui_gz.h             # Gzipped web_ui.html (15,623 bytes PROGMEM)
├── lib/
│   ├── Preferences/            # Flash-backed NVS replacement (userdata sector)
│   └── WebSockets/             # Trimmed WebSocketsServer (non-SSL, deduplicated SHA1/b64)
└── src/
    ├── BekenNeoPixel.h/.cpp    # BK7231T hardware SPI MOSI WS2812B driver
    └── main.cpp                # State, 18 scenes, dual buttons, HTTP/WS/UDP, SNTP
```

---

## 2. Target SoC & Flash Partition Map (`BK7231T` / `wb3l`)

- **SoC:** Beken BK7231T (ARM968E-S @ `120 MHz`, `256 KiB` SRAM, `2 MiB` internal flash).
- **LibreTiny Partition Layout** (`beken-72xx.json` & `beken-7231t-tuya.json`):

| Partition | Offset | Size | Purpose / Usage |
| :--- | :--- | :--- | :--- |
| `bootloader` | `0x000000` | `68 KiB` (`0x011000`) | Stock Tuya `BK7231S_1.0.5` bootloader (**do not overwrite**) |
| `app` | `0x011000` | `1.1 MiB` (`0x121000`) | Active firmware slot (`max_size = 1,083,136 B` after CRC16 framing) |
| `download` | `0x132000` | `664 KiB` (`0x0A6000`) | Reserved OTA staging partition |
| `kvs` | `0x1D8000` | `32 KiB` (`0x008000`) | LibreTiny FlashDB partition |
| `calibration` | `0x1E0000` | `4 KiB` (`0x001000`) | Wi-Fi RF calibration (**do not erase**) |
| `ble_bonding` | `0x1E1000` | `4 KiB` (`0x001000`) | Reserved |
| `userdata` | `0x1E3000` | `116 KiB` (`0x01D000`) | Used by [Preferences.cpp](lib/Preferences/Preferences.cpp) at `0x1E3000` (`4 KiB`) |
| `tuya` | `0x1ED000` | `76 KiB` (`0x013000`) | Stock Tuya data |

> [!CAUTION]
> **CRC16 Flash Interleaving:** BK7231T executes flash blocks containing CRC16 checksums every 32 bytes. Always flash `.uf2` (or `ltchiptool`-generated images), never `raw_firmware.bin` directly, and never write across `0x000000` or `0x1E0000`.

---

## 3. Custom Drivers, Shims & BK7231T Optimizations

### A. Hardware SPI WS2812B Driver ([BekenNeoPixel.cpp](src/BekenNeoPixel.cpp))

- **Why direct SPI registers:** LibreTiny's `beken-7231t` builds `framework-beken-bdk` with `CFG_USE_SPI = 0` and `CFG_USE_SPI_MASTER = 0`, and Wi-Fi interrupts disrupt software bit-banging.
- **Implementation:** Directly programs `SPI_BASE (0x00802700)`:
  1. Enables SPI clock via `ICU_DEV_NAME` (`CMD_CLK_PWR_UP`, `PWD_SPI_CLK_BIT`) sourced from the exact **26 MHz XTAL** (`CMD_CONF_PCLK_26M`, `PCLK_POSI_SPI`).
  2. Muxes SPI onto `P14–P17` via `GPIO_DEV_NAME` (`CMD_GPIO_ENABLE_SECOND`, `GFUNC_MODE_SPI`), placing MOSI on **`P16`**.
  3. Configures `SPI_CTRL = MSTEN | SPIEN | (4 << SPI_CKR_POSI)` → `26 MHz / (2 * 5) = 2.6 MHz` (`384.6 ns` per SPI bit).
  4. Encodes each WS2812B bit into **3 SPI bits** (`0` → `100` = `385/769 ns`, `1` → `110` = `769/385 ns`), streaming 3 SPI bytes per color channel into `SPI_DAT` inside `GLOBAL_INT_DISABLE()` / `GLOBAL_INT_RESTORE()`.
  5. With `MAX_LEDS = 60`, a full frame (`59 * 9 = 531` SPI bytes) takes **~1.7 ms**, minimizing interrupt lock time during Wi-Fi traffic.
- **Pin constraint:** `ledPin` cannot move WS2812B off `P16` (MOSI is fixed), and `GFUNC_MODE_SPI` claims `P14–P17` — do not attach buttons or sensors to `P14–P17`.

### B. Flash-Backed `Preferences` ([lib/Preferences/Preferences.cpp](lib/Preferences/Preferences.cpp))

- **Why custom `Preferences`:** LibreTiny's core provides `Preferences.h` (`class IPreferences`) without an implementation `.cpp`.
- **Implementation:** Implements `Preferences` over `lt_flash_read`, `lt_flash_erase_block`, and `lt_flash_write` using one `4 KiB` sector at `FLASH_USERDATA_OFFSET` (`0x1E3000`):
  - Magic `"CLW2"` (`0x434C5732`), CRC32 integrity check, up to `48` keys, and a `768`-byte compact `data` payload (sufficient for all scalar/string settings, 3 zones, 6 presets, and up to `60` painted RGB LEDs = `180` bytes).
  - **Wear protection:** `markDirty()` debounces writes by `1500 ms` (`flushNvsIfNeeded()`), and unchanged values do not trigger flash erases.

### C. Trimmed `WebSocketsServer`, SNTP Time & Micro-Optimizations

- **Local `lib/WebSockets/`:**
  - Uses `-DWEBSOCKETS_NETWORK_TYPE=4` (`NETWORK_ESP32`) + `-DCORE_HAS_LIBB64` (LibreTiny's `LwIPClient::setTimeout()` takes seconds, matching `NETWORK_SET_TIMEOUT_IN_SECONDS`).
  - Removed `WebSocketsClient.*`, `SocketIOclient.*`, `WebSockets4WebServer.h`, and duplicate `libb64/`.
  - Guarded `HAS_SSL` / `setNoDelay()` under `LIBRETINY` so `MbedTLSClient` is never linked, and prefixed `SHA1*` symbols with `ws_` in `libsha1.h` to avoid collisions with `libsupplicant_bk7231u.a`.
- **SNTP Time (`src/main.cpp`):**
  - Uses LwIP SNTP (`sntp_setoperatingmode`, `sntp_setservername`, `sntp_init`) via `wb3lConfigTime()`.
  - Uses `gettimeofday(&tv, nullptr)` + `gmtime()` instead of `newlib`'s `time()` so `libnosys.a(gettod.o)` is never pulled in over LibreTiny's `_gettimeofday`.
- **OLED/BLE/Touch/Joystick Removal Gains:**
  - Dropped `Adafruit_GFX`, `Adafruit_SSD1306`, `FreeSansBold*` fonts, `QRCode`, software `Wire`, `SPI` stub, `prevOledBuf[1024]`, `currentAlbumArt[512]`, `default_album_art_64[512]`, and reduced `MAX_LEDS` from `300` to `60` + `handleUdpSync()` shared `pkt[384]` stack buffer.
  - **Result:** Flash dropped from `671,376 B` (`62.0%`) to **`587,600 B` (`54.2%`)** (`-83.8 KB`), and RAM dropped from `127,740 B` (`48.7%`) to **`121,128 B` (`46.2%`)** (`-6.6 KB`), leaving **`~141 KB` free RAM** and **`~495 KB` free app flash**.

---

## 4. Runtime Flow

```
setup()
 ├── loadSettings()          # Read PrefStore ("CLW2") from 0x1E3000
 ├── initStrip()             # Init 2.6 MHz SPI MOSI (P16) & clear LEDs
 ├── setupButtons()          # Configure P8 (Left) & P9 (Right) INPUT_PULLUP
 ├── Wi-Fi STA -> AP_STA     # Probe DEFAULT_SSIDS/customSsid -> fallback SoftAP
 ├── MDNS + wb3lConfigTime() # chaos-light.local + LwIP SNTP
 └── HTTP (:80) + WS (:81) + UDP (21324, 4048)

loop()
 ├── server.handleClient()   # Web Studio UI + REST + WLED /json/*
 ├── webSocket.loop()        # Real-time 0xAA streaming, 0xAB paint, WLED JSON
 ├── handleUdpSync()         # WLED UDP & DDP pixel packets
 ├── updateEffects()         # 18 scenes, sunrise, pomodoro, playlist -> SPI show()
 ├── flushNvsIfNeeded()      # Deferred flash write (1.5s after last change)
 └── handleButtons()         # Debounced P8/P9 1x/2x/3x/4x/hold/combo -> 16 actions
```

---

## 5. Important Notes for Future Work

1. **Updating the Web UI (`web_ui.html` → `web_ui_gz.h`):**
   - Edit [web_ui.html](web_ui.html), then re-generate [include/web_ui_gz.h](include/web_ui_gz.h) with Python `gzip.compress(..., compresslevel=9, mtime=0)` before running `pio run`.
2. **Adding Web OTA Updates:**
   - With `~495 KB` free in `app` and a `664 KiB` `download` partition (`0x132000`), LibreTiny's `Update` / `OTA` library can be wired to a `/update` endpoint so future updates happen over Wi-Fi without `CEN` or the C3 bridge.
3. **Serial Debugging via ESP32-C3 Bridge (`UART1` vs `UART2`):**
   - LibreTiny routes `Serial` to **`UART2` (`P0` TX2 / `P1` RX2)** by default. [platformio.ini](platformio.ini) sets `-DLT_UART_DEFAULT_PORT=1` so `Serial` logs and LibreTiny's `LT_AUTO_DOWNLOAD_REBOOT` handler run on **`UART1` (`P10`/`P11`)** over `/dev/ttyACM0`.
4. **Expanding `MAX_LEDS` or `PrefStore`:**
   - Increasing `MAX_LEDS` above `60` increases `bufR/G/B/paintBuf/heat` by `5 bytes` per LED and `PrefStore::data` must stay large enough for `ledCount * 3` + ~`300` bytes of scalar keys (staying under `4096` bytes total for `PrefStore`, or switch to `library-flashdb` on `kvs` at `0x1D8000`).
5. **Reverting to Stock Tuya Firmware:**
   - Restore the `2 MiB` dump at `wb3l_backup.bin` with `ltchiptool flash write -d /dev/ttyACM0 -B 115200 -b 115200 -s 0x0 -f bk7231t wb3l_backup.bin`.
