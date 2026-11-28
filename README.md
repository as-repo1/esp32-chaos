# esp32-chaos

A consolidated monorepo of ESP32, ESP32-S3, and ESP32-C3 SuperMini firmware projects, web studios, desktop companions, dual-display hubs, motor controllers, retro arcade consoles, and on-device TinyLLM experiments.

---

## Project Matrix

| Project | Target MCU | Framework / Toolchain | Displays & Peripherals | Summary |
|---|---|---|---|---|
| [`c3-mini/c3_light_studio`](c3-mini/c3_light_studio/README.md) | ESP32-C3 SuperMini | Arduino (`arduino-cli`) | 1.3" SH1106 OLED, WS2812B strip, `TTP223` touch, HW-504 joystick/button, LiPo ADC | **Chaos Light** smart LED, 7-page OLED & Mochi desk pet studio with BLE GATT (`ble_remote.html`), WLED/DDP sync, and embedded Web UI |
| [`c3-mini/c3_lumios`](c3-mini/c3_lumios/c3_lumios.ino) | ESP32-C3 SuperMini | Arduino | SH1106 OLED, WS2812B strip, HC-SR04 sonar, servo, buzzer, touch | **LumiOS** modular C3 firmware with NVS dynamic GPIO pins, BLE Media Dial, 4 OLED arcade games, and WebSocket studio |
| [`c3-mini/c3_wled_mini`](c3-mini/c3_wled_mini/c3_wled_mini.ino) | ESP32-C3 SuperMini | Arduino | DRV8833 dual H-bridge (stepper / dual DC), onboard/external LED, `TTP223` | **C3-Mini Motor Studio** non-blocking full/half-step & PWM DC motor web controller |
| [`s3/esp32_wled_lite`](s3/README.md) | ESP32-S3 N16R8 | Arduino | 1.3" SH1106 OLED, 59-LED WS2812B, HC-SR04 radar, SG90 servo, piezo buzzer, touch + 4 buttons | **LumiOS S3** smart desk OS with BLE HID (Media/Mouse/Keys), air-fader sonar, Now Playing album art HUD, and 4 mini-games |
| [`s3/chaos-esp32-light`](s3/chaos-esp32-light/README.md) | ESP32 / ESP32-S3 | WLED + LittleFS Web Bundle | WS2812B / WS2811 / SK6812 LEDs | **Chaos ESP32 Light** offline Cinema Ambilight, anti-flicker screen sync, and 256-band Web Audio FFT studio |
| [`s3/esp32_s3_tiny_llm`](s3/esp32_s3_tiny_llm/README.md) | ESP32-S3 N16R8 | Arduino (`OPI PSRAM`) | 1.3" I2C OLED, push button | Offline 260K-parameter Llama-2 transformer inference (`stories260K.bin`, `tok512.bin`) with interactive OLED story quests |
| [`s3/ckg`](s3/ckg/README.md) | Documentation / Graph | Static HTML + Python | — | Code Knowledge Graph (30 nodes, 38 edges) mapping the ESP32-S3 Ambilight ecosystem |
| [`nanoDeck-esp32`](nanoDeck-esp32/README.md) | ESP32 (`esp32dev`) | PlatformIO + SPIFFS | 1.8" ST7735 TFT + 0.96" SSD1306 OLED, BMP280, DHT11, 2 switches | **NanoDeck** FreeRTOS dual-display mini-OS (Zambretti weather, Pomodoro, Docker/system monitor, BLE Cassette deck, FFT/oscilloscope, Desk Pet & Nano Jumper) |
| [`chaos-desky`](chaos-desky/README.md) | ESP32 (`esp32dev`) | PlatformIO + LittleFS | 1.8" ST7735 TFT + 0.96" SSD1306 OLED, BMP180, DHT11, 2 switches | **chaos-desky** 13-page TFT / 6-mode OLED desktop companion with 15 watchfaces, 11 themes, and LittleFS portal |
| [`chaos-STATION`](chaos-STATION/README.md) | ESP32 (`esp32dev`) | PlatformIO + LittleFS | 1.8" ST7735 TFT + 0.96" SSD1306 OLED, BMP180, DHT11 | **chaos STATION** dual-display smart weather hub with captive portal QR onboarding and 4 synced themes |
| [`chaos-nothing`](chaos-nothing/README.md) | ESP32 (`esp32dev`) | PlatformIO + LittleFS | 1.8" ST7735 TFT + 0.96" SSD1306 OLED, BMP180/280, DHT11, 2 switches | **chaos-arcade** dual-screen retro console running Tetris & Dino Run with sensor-seeded RNG and LittleFS high scores |
| [`esp-web`](esp-web/platformio.ini) | ESP32 (`esp32dev`) | PlatformIO + LittleFS | 1.8" ST7735 TFT, SSD1306 OLED, SD card, BMP085, DHT11 | Dual-display ESP32 LittleFS web station with BLE GATT and ArduinoOTA |

---

## Repository Layout

```text
esp32-chaos/
├── c3-mini/
│   ├── WIRING.md                  # ESP32-C3 SuperMini pinout & subsystem wiring
│   ├── ble_remote.html            # Standalone offline Web Bluetooth remote for Chaos Light
│   ├── flash_wled.py              # esptool WLED v16.0.1 flasher + Improv Wi-Fi provisioner
│   ├── WLED_16.0.1_ESP32-C3.bin   # Prebuilt ESP32-C3 WLED firmware binary
│   ├── bootloader_c3_8m.bin       # ESP32-C3 bootloader binary
│   ├── partitions_c3_4m.bin       # ESP32-C3 4 MB partition table binary
│   ├── c3_light_studio/           # Chaos Light firmware, Web Studio UI, docs & screenshots
│   ├── c3_lumios/                 # LumiOS C3 modular firmware
│   └── c3_wled_mini/              # DRV8833 stepper / dual-DC motor & LED controller
├── s3/
│   ├── README.md                  # LumiOS S3 overview & wiring
│   ├── PIN-diagram.md             # Dedicated ESP32-S3 N16R8 wiring schematic
│   ├── local_server.py            # Local companion telemetry / sync server
│   ├── media_sync.py              # Desktop media & album-art sync bridge
│   ├── esp32_backup_4mb.bin       # 4 MB ESP32 flash backup image
│   ├── esp32_wled_lite/           # LumiOS S3 firmware
│   ├── chaos-esp32-light/         # Chaos ESP32 Light web studio & bundle builder
│   ├── esp32_s3_tiny_llm/         # Arduino sketch & Llama-2 engine for ESP32-S3
│   ├── s3_tiny_llm/               # Standalone C runner & header conversion tools
│   └── ckg/                       # Code Knowledge Graph (JSON, Mermaid, DOT, HTML explorer)
├── nanoDeck-esp32/                # FreeRTOS dual-display NanoDeck mini-OS + host tools
├── chaos-desky/                   # Dual-display tactical desktop hub
├── chaos-STATION/                 # Dual-display smart weather command hub
├── chaos-nothing/                 # Dual-display retro arcade station (Tetris / Dino Run)
├── esp-web/                       # PlatformIO dual-display LittleFS + BLE + OTA station
├── .gitignore
└── README.md
```

---

## Sub-Project Highlights

### 1. ESP32-C3 SuperMini (`c3-mini/`)
- **[Chaos Light (`c3_light_studio`)](c3-mini/c3_light_studio/README.md)**: All-in-one WS2812B LED (`MAX_LEDS = 300`), SH1106 128×64 OLED, and `TTP223` capacitive touch firmware. Includes 18 scenes, 3-zone split, Pixel Painter, 7 OLED pages (7 watchfaces, 5 companion faces with interactive Mochi petting, 8 ambient animations, 24-bar spectrum, QR card, 13-item setup menu), WebSocket `:81` audio/screen sync, WLED JSON/UDP (`21324`), DDP (`4048`), and BLE GATT (`Chaos Light`).
  - Docs: [User Manual](c3-mini/c3_light_studio/docs/USER_MANUAL.md) · [Hardware & Wiring](c3-mini/c3_light_studio/docs/HARDWARE_WIRING.md) · [API Reference](c3-mini/c3_light_studio/docs/API_REFERENCE.md)
  - Offline BLE UI: [`c3-mini/ble_remote.html`](c3-mini/ble_remote.html)
- **[LumiOS C3 (`c3_lumios`)](c3-mini/c3_lumios/c3_lumios.ino)**: Modular C3 firmware with NVS-persisted dynamic GPIO pin mapping (`PinConfig`), 10 NeoPixel effects, U8g2 OLED media/karaoke HUD, 4 arcade mini-games (`Snake`, `Brick Breaker/Pong`, `Space Invaders`, `Flappy Pixel`), interrupt sonar + servo radar, async tone FX, and BLE Keyboard media dial.
- **[C3-Mini Motor Studio (`c3_wled_mini`)](c3-mini/c3_wled_mini/c3_wled_mini.ino)**: WebServer UI for driving a DRV8833 dual H-bridge (non-blocking full/half-step stepper + auto-oscillation or dual PWM DC motors) and status/WS2812B LEDs.
- **[WLED Flasher (`flash_wled.py`)](c3-mini/flash_wled.py)**: Flashes `WLED_16.0.1_ESP32-C3.bin` via `esptool` and provisions Wi-Fi over serial using Improv.

### 2. ESP32-S3 Ecosystem (`s3/`)
- **[LumiOS S3 (`s3/esp32_wled_lite`)](s3/README.md)**: ESP32-S3-DevKitC-1 N16R8 desk OS with 1.3" SH1106 OLED carousel, multi-profile BLE HID (Media Dial, Wireless Mouse, Keyboard Hotkeys), HC-SR04 air-fader & presence radar, SG90 servo sweeper, LEDC sound FX, and desktop sync scripts ([`media_sync.py`](s3/media_sync.py), [`local_server.py`](s3/local_server.py)).
- **[Chaos ESP32 Light (`s3/chaos-esp32-light`)](s3/chaos-esp32-light/README.md)**: Cinema Ambilight & 256-band Web Audio FFT studio compiled into a single offline LittleFS bundle (`build_bundle.py`).
  - Docs: [User Manual](s3/chaos-esp32-light/MANUAL.md) · [Hardware Guide](s3/chaos-esp32-light/HARDWARE.md) · [Architecture](s3/chaos-esp32-light/ARCHITECTURE.md) · [API](s3/chaos-esp32-light/API.md)
- **[TinyLLM (`s3/esp32_s3_tiny_llm` & `s3/s3_tiny_llm`)](s3/esp32_s3_tiny_llm/README.md)**: Runs a 260K-parameter Llama-2 model locally in ESP32-S3 OPI PSRAM with a button-driven OLED quest interface.
- **[Code Knowledge Graph (`s3/ckg`)](s3/ckg/README.md)**: Interactive HTML5 canvas explorer ([`s3/ckg/index.html`](s3/ckg/index.html)) and Mermaid/DOT/Cytoscape exports documenting the S3 Ambilight architecture.

### 3. Dual-Display ESP32 Desk Companions (`nanoDeck-esp32/`, `chaos-desky/`, `chaos-STATION/`, `chaos-nothing/`, `esp-web/`)
Shared core hardware pattern: **ESP32 (`esp32dev`) + 1.8" SPI ST7735 TFT (128×160) + 0.96" I2C SSD1306 OLED (128×64) + DHT11 + BMP180/280** (plus dual mechanical switches on `GPIO 25` / `GPIO 26` for NanoDeck, chaos-desky, and chaos-nothing):
- **[NanoDeck (`nanoDeck-esp32`)](nanoDeck-esp32/README.md)**: FreeRTOS dual-core mini-OS (`TFT_eSPI`, `NimBLE`, `ESPAsyncWebServer`, SPIFFS) with 48h weather graphs, Zambretti forecasting, checklist notepad, Docker/system telemetry, BLE Cassette Media Remote, 16-band FFT/oscilloscope, Desk Pet (`AppPet`), Nano Jumper (`AppGame`), and host server ([`server/server.py`](nanoDeck-esp32/server/server.py)).
  - Docs: [Architecture](nanoDeck-esp32/README_ARCHITECTURE.md) · [Pin Diagram](nanoDeck-esp32/README_PIN_DIAGRAM.md) · [App Catalogue](nanoDeck-esp32/CATALOGUE.md)
- **[chaos-desky](chaos-desky/README.md)**: 13-page TFT carousel + 6-mode OLED hub with 15 watchfaces, 11 color themes, Pomodoro, To-Do board, and LittleFS web command portal.
- **[chaos STATION](chaos-STATION/README.md)**: Smart weather station with QR Wi-Fi captive portal provisioning and 4 synchronized themes (`Nord`, `Cyberpunk`, `Coder`, `Gruvbox`).
- **[chaos-arcade (`chaos-nothing`)](chaos-nothing/README.md)**: Dual-screen retro arcade (Tetris & Dino Run) with environment-seeded RNG and LittleFS high-score leaderboard.
- **[esp-web](esp-web/src/main.cpp)**: PlatformIO ESP32 dual-display + SD card + BLE GATT + ArduinoOTA + LittleFS web interface.

---

## Quick Build & Flash

### PlatformIO Projects (`nanoDeck-esp32`, `chaos-desky`, `chaos-STATION`, `chaos-nothing`, `esp-web`)
```bash
cd nanoDeck-esp32   # or chaos-desky / chaos-STATION / chaos-nothing / esp-web
pio run -t upload
pio run -t uploadfs # upload LittleFS / SPIFFS web assets where applicable
pio device monitor -b 115200
```

### Arduino CLI Sketches (`c3-mini`, `s3`)
```bash
# Example: Chaos Light on ESP32-C3 SuperMini
arduino-cli compile --upload -p /dev/ttyACM0 \
  --fqbn esp32:esp32:nologo_esp32c3_super_mini:PartitionScheme=no_ota,FlashMode=dio \
  c3-mini/c3_light_studio

# Example: WLED v16.0.1 prebuilt binary on ESP32-C3
python3 c3-mini/flash_wled.py /dev/ttyACM0 <SSID> <PASSWORD>
```

---

## Secrets & Local Files Hygiene

The root [`.gitignore`](.gitignore) excludes PlatformIO caches (`.pio/`, `.pioenvs/`, `.piolibdeps/`), Python caches (`__pycache__/`, `*.py[cod]`), Arduino CLI outputs (`*.ino.bin`, `*.ino.elf`), `node_modules/`, and sensitive local config files (`credentials.h`, `secrets.h`, `.env*`, `*.pem`, `*.key`, `nanoDeck-esp32/data/config.json`). Before pushing changes to any sub-project, verify Wi-Fi credentials or API keys are placed in ignored local config files rather than committed headers.
