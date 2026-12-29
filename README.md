<div align="center">

# ⚡ esp32-chaos

**All-in-one ESP32, ESP32-S3, ESP32-C3 & WB3L Hardware Lab**  
*Smart Ambient Lighting • Dual-Display Desk Companions • Linux DeskHUD • Retro Mini-OS & Arcade • On-Device TinyLLM • Custom WLED*

![ESP32](https://img.shields.io/badge/ESP32-WROOM%20%2F%20DevKit-E7352C?style=for-the-badge&logo=espressif&logoColor=white)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-N16R8%20OPI%20PSRAM-F59E0B?style=for-the-badge&logo=espressif&logoColor=white)
![ESP32-C3](https://img.shields.io/badge/ESP32--C3-SuperMini-0EA5E9?style=for-the-badge&logo=espressif&logoColor=white)
![BK7231T](https://img.shields.io/badge/WB3L-BK7231T%20LibreTiny-10B981?style=for-the-badge)
![Toolchains](https://img.shields.io/badge/Build-PlatformIO%20%7C%20Arduino%20CLI-6366F1?style=for-the-badge)

<p>
  <a href="#-start-here-quick-project-picker"><strong>🧭 Quick Picker</strong></a> •
  <a href="#-visual-showcase"><strong>📸 Showcase</strong></a> •
  <a href="#-browse-by-hardware"><strong>🔌 Browse by Board</strong></a> •
  <a href="#-ecosystem-map"><strong>🗺️ Ecosystem Map</strong></a> •
  <a href="#-build--flash"><strong>🚀 Build & Flash</strong></a> •
  <a href="#-repository-map"><strong>📂 Folder Tree</strong></a>
</p>

</div>

---

## 🧭 Start Here: Quick Project Picker

Everything is organized cleanly by target silicon at the top level ([`esp32-c3/`](esp32-c3/README.md), [`esp32-s3/`](esp32-s3/README.md), [`esp32/`](esp32/README.md), [`wb3l/`](wb3l/README.md), [`backups/`](backups/README.md)). Pick what you want to build or flash:

| Goal | Recommended Project | Hardware | Key Highlights |
| :--- | :--- | :--- | :--- |
| **Smart LED Strip + OLED + Mochi Pet** | [`esp32-c3/c3_light_studio`](esp32-c3/c3_light_studio/README.md) | ESP32-C3 / WROOM | 32 scenes, Monitor/Wall Ambilight, 7 OLED pages, WLED/DDP, Web + OTA |
| **Cinema Ambilight + 256-Band FFT** | [`esp32-s3/chaos-esp32-light`](esp32-s3/chaos-esp32-light/README.md) | ESP32 / ESP32-S3 | Single-file LittleFS Web Studio, anti-flicker screen sync |
| **WLED v16 + Built-In OLED Studio** | [`esp32/wled-chaos`](esp32/wled-chaos/platformio_override.ini) | ESP32 (`chaos_wled_esp32`) | Official WLED `v16.0.1` + `audioreactive` + 7-page OLED usermod |
| **Tuya WB3L LED Strip Controller** | [`wb3l/wb3l_chaos_light`](wb3l/wb3l_chaos_light/README.md) | WB3L (`BK7231T`) | 3.25 MHz SPI NeoPixel driver, 32 scenes, LiPo estimator, UF2 OTA |
| **Linux PC Telemetry OLED HUD** | [`esp32-c3/c3_deskhud`](esp32-c3/c3_deskhud/README.md) | ESP32-C3 + OLED | USB Serial / Wi-Fi CPU, media, Pomodoro & Cyber-Cat screensaver |
| **Dual-Screen Smart Desk Hub** | [`esp32/nanoDeck-esp32`](esp32/nanoDeck-esp32/README.md) | ESP32 + ST7735 + OLED | FreeRTOS mini-OS: Zambretti weather, Docker stats, BLE Cassette, Desk Pet |
| **Dual-Screen Weather / Retro Arcade** | [`esp32/chaos-desky`](esp32/chaos-desky/README.md) · [`esp32/chaos-nothing`](esp32/chaos-nothing/README.md) | ESP32 + ST7735 + OLED | 15 watchfaces & 11 themes (`desky`) or Tetris & Dino Run (`nothing`) |
| **On-Device Offline AI Storyteller** | [`esp32-s3/esp32_s3_tiny_llm`](esp32-s3/esp32_s3_tiny_llm/README.md) | ESP32-S3 N16R8 + OLED | 260K-param Llama-2 running locally in OPI PSRAM |
| **Joystick Retro Desktop Mini-OS** | [`esp32-s3/s3_mini_os`](esp32-s3/s3_mini_os/README.md) | ESP32-S3 + ST7735 | Paint, Breakout, Calculator & RGB LED Studio controlled by thumbstick |
| **Flash WB3L / BK7231T Without FTDI** | [`esp32-c3/c3_uart_bridge`](esp32-c3/c3_uart_bridge/README.md) · [`esp32/wroom_uart_bridge`](esp32/wroom_uart_bridge/src/main.cpp) | ESP32-C3 or WROOM | High-buffer `115200`-baud UART bridges for `ltchiptool` |

---

## 📸 Visual Showcase

<table>
  <tr>
    <td align="center" width="50%">
      <img src="esp32-s3/chaos-esp32-light/docs/screenshots/hero_dashboard.png" alt="Chaos ESP32 Light Web Studio" width="100%"/>
      <br/><sub><b>Chaos ESP32 Light</b> — Cinema Ambilight & HSV Studio (<code>esp32-s3/chaos-esp32-light</code>)</sub>
    </td>
    <td align="center" width="50%">
      <img src="esp32-c3/c3_light_studio/docs/images/web_light.png" alt="Chaos Light C3 Web Studio" width="100%"/>
      <br/><sub><b>Chaos Light Studio</b> — 32 Scenes, Gradients & OTA (<code>esp32-c3/c3_light_studio</code>)</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="esp32-c3/c3_light_studio/docs/images/oled_faces_grid.png" alt="OLED Companion Faces & Mochi" width="100%"/>
      <br/><sub><b>128×64 OLED Companion Faces</b> — Mochi Touch Petting & Expressions</sub>
    </td>
    <td align="center" width="50%">
      <img src="esp32-c3/c3_light_studio/docs/images/oled_watchfaces_grid.png" alt="OLED Watchfaces" width="100%"/>
      <br/><sub><b>7 OLED Watchfaces</b> — Digital, Analog, Split-Flap & Telemetry HUD</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="wb3l/wb3l_chaos_light/docs/images/ui-laptop-light.png" alt="WB3L Chaos Light UI" width="100%"/>
      <br/><sub><b>WB3L Chaos Light</b> — 2D Spectrum & LiPo Monitor (<code>wb3l/wb3l_chaos_light</code>)</sub>
    </td>
    <td align="center" width="50%">
      <img src="esp32/chaos-STATION/images/e1.jpg" alt="ESP32 Dual-Display Hardware" width="100%"/>
      <br/><sub><b>Dual-Display ESP32 Desk Hardware</b> — 1.8" ST7735 TFT + 0.96" OLED (<code>esp32/chaos-STATION</code>)</sub>
    </td>
  </tr>
</table>

---

## 🔌 Browse by Hardware

### 1. ESP32-C3 SuperMini ([`esp32-c3/`](esp32-c3/README.md))

> Compact single-core RISC-V builds for desk lighting, OLED companions, motor control, and USB-UART bridging. See [C3-Mini Pinout & Wiring](esp32-c3/WIRING.md).

| Project | Purpose | Key Features & Links |
|---|---|---|
| **[`esp32-c3/c3_light_studio`](esp32-c3/c3_light_studio/README.md)** | Smart LED + OLED + Mochi Studio | Custom `ChaosRmtStrip` RMT driver + 16-bit gamma, 32 scenes, favorites, 8 presets, Monitor & Wall Split Ambilight, dual-button mapping, `ArduinoOTA`/HTTP OTA · [Manual](esp32-c3/c3_light_studio/docs/USER_MANUAL.md) · [Wiring](esp32-c3/c3_light_studio/docs/HARDWARE_WIRING.md) · [API](esp32-c3/c3_light_studio/docs/API_REFERENCE.md) |
| **[`esp32-c3/c3_lumios`](esp32-c3/c3_lumios/c3_lumios.ino)** | Modular Desk OS | NVS dynamic GPIO `PinConfig`, 10 NeoPixel FX, U8g2 karaoke/media HUD, 4 OLED mini-games, sonar/servo radar, BLE Media Dial |
| **[`esp32-c3/c3_wled_mini`](esp32-c3/c3_wled_mini/c3_wled_mini.ino)** | Motor & LED Controller | WebServer UI for DRV8833 dual H-bridge (full/half-step stepper, auto-oscillate, dual PWM DC) + WS2812B |
| **[`esp32-c3/c3_deskhud`](esp32-c3/c3_deskhud/README.md)** | Linux PC OLED Companion | USB Serial + Wi-Fi HUD (media, system vitals, notifications, Pomodoro, clock), 6 screensavers, [`deskhud_daemon.py`](esp32-c3/c3_deskhud/daemon/deskhud_daemon.py) |
| **[`esp32-c3/c3_uart_bridge`](esp32-c3/c3_uart_bridge/README.md)** | BK7231T / WB3L Flasher | `HWCDC` `115200`-baud passthrough (`GPIO 6/7`) with 16 KB/8 KB buffers for `ltchiptool` |
| **[`esp32-c3/ble_remote.html`](esp32-c3/ble_remote.html)** | Offline Web Bluetooth UI | Zero-install BLE remote + `Now Playing -> OLED` 64×64 pixel cover-art pusher |
| **[`esp32-c3/flash_wled.py`](esp32-c3/flash_wled.py)** | Prebuilt WLED Provisioner | Flashes [`WLED_16.0.1_ESP32-C3.bin`](esp32-c3/WLED_16.0.1_ESP32-C3.bin) + Improv Wi-Fi setup over serial |

---

### 2. ESP32-S3 N16R8 ([`esp32-s3/`](esp32-s3/README.md))

> High-RAM / OPI PSRAM builds for local TinyLLM inference, multi-sensor desk OS, Cinema Ambilight, and TFT gaming. See [S3 Pin Diagram](esp32-s3/PIN-diagram.md).

| Project | Purpose | Key Features & Links |
|---|---|---|
| **[`esp32-s3/esp32_wled_lite`](esp32-s3/README.md)** | LumiOS S3 Desk OS | SH1106 OLED carousel, multi-profile BLE HID (Media/Mouse/Keys), HC-SR04 air-fader radar, SG90 servo, 4 games · [Sync](esp32-s3/media_sync.py) · [Server](esp32-s3/local_server.py) |
| **[`esp32-s3/chaos-esp32-light`](esp32-s3/chaos-esp32-light/README.md)** | Cinema Ambilight Studio | Offline single-file LittleFS web studio (`build_bundle.py`), scene-cut snap, 256-band Web Audio FFT · [Manual](esp32-s3/chaos-esp32-light/MANUAL.md) · [Hardware](esp32-s3/chaos-esp32-light/HARDWARE.md) · [API](esp32-s3/chaos-esp32-light/API.md) |
| **[`esp32-s3/s3_mini_os`](esp32-s3/s3_mini_os/README.md)** | Joystick Desktop Mini-OS | `128×160` ST7735 cursor GUI with LED Studio (`GPIO 48`), PSRAM Paint, Breakout, Calculator & diagnostics |
| **[`esp32-s3/s3_tft_joystick_test`](esp32-s3/s3_tft_joystick_test/README.md)** | TFT & Joystick Bring-Up | Interactive serial CLI (`STATUS`, `TEST`, `ROT`, pin remap) + HTTP JSON telemetry |
| **[`esp32-s3/esp32_s3_tiny_llm`](esp32-s3/esp32_s3_tiny_llm/README.md)** | On-Device 260K Llama-2 | Offline transformer inference (`stories260K.bin`, `tok512.bin`) + OLED story adventure + [`s3_tiny_llm`](esp32-s3/s3_tiny_llm/run.c) C runner |
| **[`esp32-s3/ckg`](esp32-s3/ckg/README.md)** | Code Knowledge Graph | 30-node / 38-edge ontology of the S3 Ambilight stack with interactive [HTML Explorer](esp32-s3/ckg/index.html) |

---

### 3. ESP32 DevKit / WROOM ([`esp32/`](esp32/README.md))

> Dual-display desk builds share a common wiring layout: **1.8" SPI ST7735 TFT (`128×160`) + 0.96" I2C SSD1306 OLED (`128×64`) + DHT11 + BMP180/280 + Dual Switches (`GPIO 25/26`)**.

| Project | Purpose | Key Features & Links |
|---|---|---|
| **[`esp32/nanoDeck-esp32`](esp32/nanoDeck-esp32/README.md)** | FreeRTOS Dual-Display OS | `TFT_eSPI`, `NimBLE` Cassette remote, 48h weather graphs, Zambretti storm forecast, Docker/system monitor, FFT/scope, Desk Pet (`AppPet`), Nano Jumper (`AppGame`) · [Arch](esp32/nanoDeck-esp32/README_ARCHITECTURE.md) · [Pins](esp32/nanoDeck-esp32/README_PIN_DIAGRAM.md) · [Catalogue](esp32/nanoDeck-esp32/CATALOGUE.md) |
| **[`esp32/chaos-desky`](esp32/chaos-desky/README.md)** | Tactical Desktop Hub | 13-page TFT carousel, 6 OLED modes, 15 watchfaces, 11 color themes, Pomodoro, To-Do board & LittleFS portal |
| **[`esp32/chaos-STATION`](esp32/chaos-STATION/README.md)** | Smart Weather Hub | QR captive portal onboarding + 4 live-synced themes (`Nord`, `Cyberpunk`, `Coder`, `Gruvbox`) |
| **[`esp32/chaos-nothing`](esp32/chaos-nothing/README.md)** | Dual-Screen Retro Arcade | Tetris & Dino Run with environmental-sensor RNG entropy and LittleFS high scores · [Manual](esp32/chaos-nothing/Instruction-manual.md) |
| **[`esp32/wled-chaos`](esp32/wled-chaos/platformio_override.ini)** | WLED `v16.0.1` + OLED Studio | Custom `chaos_wled_esp32` PlatformIO build with `audioreactive` + [`chaos_oled_studio`](esp32/wled-chaos/usermods/chaos_oled_studio/usermod_chaos_oled_studio.h) 7-page OLED usermod |
| **[`esp32/esp-web`](esp32/esp-web/src/main.cpp)** | Dual-Display Web Station | ST7735 + SSD1306 + SD card + BLE GATT + LittleFS + ArduinoOTA |
| **[`esp32/wroom_uart_bridge`](esp32/wroom_uart_bridge/src/main.cpp)** | CBU / BK7231 Programmer | `D26`/`D27` `115200`-baud UART bridge with built-in `/update` web OTA |

---

### 4. WB3L / BK7231T ([`wb3l/`](wb3l/README.md)) & Backups ([`backups/`](backups/README.md))

| Project | Purpose | Key Features & Links |
|---|---|---|
| **[`wb3l/wb3l_chaos_light`](wb3l/wb3l_chaos_light/README.md)** | LibreTiny Smart LED Controller | Hardware-timed `3.25 MHz` SPI [`BekenNeoPixel`](wb3l/wb3l_chaos_light/src/BekenNeoPixel.cpp) driver, 32 scenes, 2D spectrum, Monitor/Wall Ambilight, LiPo runtime estimator, CRC32 flash `Preferences`, UF2 OTA · [Architecture](wb3l/wb3l_chaos_light/ARCHITECTURE.md) · [Bug Audit](wb3l/wb3l_chaos_light/BUG_AUDIT.md) |
| **[`backups/esp32_backup_4mb.bin`](backups/README.md)** | Flash Recovery | `4 MB` ESP32 flash backup image |

---

## 🗺️ Ecosystem Map

```mermaid
flowchart LR
    subgraph Host["Host PC / Mobile Tools"]
        AB["ambilight_bridge.py\n(Screen Share / DDP)"]
        DD["deskhud_daemon.py\n(Linux Vitals & Media)"]
        BLE["ble_remote.html\n(Web Bluetooth + Cover Art)"]
        OTA["ota_push.py / Web UI\n(Wireless .bin / .uf2)"]
        LT["ltchiptool\n(BK7231T Flasher)"]
    end

    subgraph Bridges["USB-to-UART Bridges"]
        C3B["esp32-c3/c3_uart_bridge"]
        WRB["esp32/wroom_uart_bridge"]
    end

    subgraph Devices["Target Firmwares"]
        CLS["c3_light_studio / wb3l_chaos_light\n(LED Studio + Ambilight)"]
        DH["esp32-c3/c3_deskhud\n(128x64 OLED HUD)"]
        WLED["esp32/wled-chaos\n(WLED v16.0.1 + OLED)"]
        DESK["nanoDeck / chaos-desky\nchaos-STATION / chaos-nothing"]
    end

    AB -- "UDP 4048 (DDP) / WS :81" --> CLS
    AB -- "UDP 4048 (DDP)" --> WLED
    OTA -- "HTTP /api/update" --> CLS
    BLE -- "BLE GATT" --> CLS
    DD -- "USB Serial / UDP 4210" --> DH
    LT -- "115200 UART" --> C3B & WRB
    C3B & WRB -. "TX/RX" .-> CLS
    Host -. "Local Server / Media" .-> DESK
```

---

## 🚀 Build & Flash

<details open>
<summary><b>PlatformIO Projects</b> (<code>esp32/*</code>, <code>esp32-c3/c3_deskhud</code>, <code>esp32-c3/c3_uart_bridge</code>, <code>wb3l/wb3l_chaos_light</code>)</summary>

```bash
cd esp32/nanoDeck-esp32   # or esp32-c3/c3_deskhud, wb3l/wb3l_chaos_light, esp32/wled-chaos, etc.
pio run -t upload
pio run -t uploadfs       # upload LittleFS / SPIFFS web assets where applicable
pio device monitor -b 115200
```

</details>

<details>
<summary><b>Arduino CLI & Wireless OTA</b> (<code>esp32-c3/*</code>, <code>esp32-s3/*</code>)</summary>

```bash
# Chaos Light on ESP32-C3 SuperMini
arduino-cli compile --upload -p /dev/ttyACM0 \
  --fqbn esp32:esp32:nologo_esp32c3_super_mini:PartitionScheme=no_ota,FlashMode=dio \
  esp32-c3/c3_light_studio

# Chaos Light wireless OTA update (ESP32-WROOM / dual-OTA partition)
python3 esp32-c3/c3_light_studio/tools/ota_push.py --ip <DEVICE_IP>

# Prebuilt WLED v16.0.1 + Improv Wi-Fi provisioning on ESP32-C3
python3 esp32-c3/flash_wled.py /dev/ttyACM0 <SSID> <PASSWORD>
```

</details>

<details>
<summary><b>Host Companion Daemons & Bridges</b> (DeskHUD & Desktop Ambilight)</summary>

```bash
# Linux DeskHUD companion daemon (auto-detects USB Serial & Wi-Fi UDP)
python3 esp32-c3/c3_deskhud/daemon/deskhud_daemon.py

# Screen Ambilight bridge (browser localhost studio or native desktop DDP)
python3 esp32-c3/c3_light_studio/tools/ambilight_bridge.py --ip <DEVICE_IP>
```

</details>

> [!TIP]
> **Local Wi-Fi Credentials Override:** `c3_light_studio`, `wb3l_chaos_light`, `s3_mini_os`, `s3_tft_joystick_test`, `wroom_uart_bridge`, and `wled-chaos` check `#if __has_include("credentials.h")` at compile time. Create a local `credentials.h` next to the sketch/config (`credentials.h` is already in [`.gitignore`](.gitignore)) so your real SSID/password stays out of git.

> [!IMPORTANT]
> **Repository Hygiene:** [`.gitignore`](.gitignore) excludes `.pio/`, `.pioenvs/`, `.piolibdeps/`, `.pio_build/`, `*.piopm`, `__pycache__/`, `.venv/`, `*.ino.bin`, `*.ino.elf`, `node_modules/`, `.env*`, `credentials.h`, `secrets.h`, and `esp32/nanoDeck-esp32/data/config.json`.

---

## 📂 Repository Map

<details>
<summary>Click to expand clean MCU-grouped directory structure</summary>

```text
esp32-chaos/
├── esp32-c3/
│   ├── README.md                  # ESP32-C3 index
│   ├── WIRING.md                  # ESP32-C3 SuperMini pinout & subsystem wiring
│   ├── ble_remote.html            # Standalone offline Web Bluetooth remote + Now Playing OLED pusher
│   ├── flash_wled.py              # esptool WLED v16.0.1 flasher + Improv Wi-Fi provisioner
│   ├── WLED_16.0.1_ESP32-C3.bin   # Prebuilt ESP32-C3 WLED firmware binary
│   ├── bootloader_c3_8m.bin       # ESP32-C3 bootloader binary
│   ├── partitions_c3_4m.bin       # ESP32-C3 4 MB partition table binary
│   ├── c3_light_studio/           # Chaos Light firmware, Web Studio UI, docs, screenshots & tools/
│   ├── c3_lumios/                 # LumiOS C3 modular firmware
│   ├── c3_wled_mini/              # DRV8833 stepper / dual-DC motor & LED controller
│   ├── c3_deskhud/                # Linux DeskHUD OLED companion + Python daemon
│   └── c3_uart_bridge/            # 115200-baud USB-CDC to UART programmer for BK7231T / WB3L
├── esp32-s3/
│   ├── README.md                  # LumiOS S3 overview & wiring
│   ├── PIN-diagram.md             # Dedicated ESP32-S3 N16R8 wiring schematic
│   ├── local_server.py            # Local companion telemetry / sync server
│   ├── media_sync.py              # Desktop media & album-art sync bridge
│   ├── esp32_wled_lite/           # LumiOS S3 firmware
│   ├── chaos-esp32-light/         # Chaos ESP32 Light web studio & bundle builder
│   ├── s3_mini_os/                # ESP32-S3 ST7735 + joystick retro desktop environment
│   ├── s3_tft_joystick_test/      # ESP32-S3 SPI TFT + joystick diagnostic & calibration sketch
│   ├── esp32_s3_tiny_llm/         # Arduino sketch & Llama-2 engine for ESP32-S3
│   ├── s3_tiny_llm/               # Standalone C runner & header conversion tools
│   └── ckg/                       # Code Knowledge Graph (JSON, Mermaid, DOT, HTML explorer)
├── esp32/
│   ├── README.md                  # ESP32 DevKit / WROOM index
│   ├── nanoDeck-esp32/            # FreeRTOS dual-display NanoDeck mini-OS + host tools
│   ├── chaos-desky/               # Dual-display tactical desktop hub
│   ├── chaos-STATION/             # Dual-display smart weather command hub
│   ├── chaos-nothing/             # Dual-display retro arcade station (Tetris / Dino Run)
│   ├── wled-chaos/                # WLED v16.0.1 fork + usermods/chaos_oled_studio/
│   ├── esp-web/                   # PlatformIO dual-display LittleFS + BLE + OTA station
│   └── wroom_uart_bridge/         # ESP32-WROOM UART programmer with web OTA
├── wb3l/
│   ├── README.md                  # WB3L / BK7231T index
│   └── wb3l_chaos_light/          # WB3L (BK7231T) Chaos Light firmware, web UI, installers & docs
├── backups/
│   ├── README.md                  # Flash backups index
│   └── esp32_backup_4mb.bin       # 4 MB ESP32 flash backup image
├── .gitignore
└── README.md
```

</details>
