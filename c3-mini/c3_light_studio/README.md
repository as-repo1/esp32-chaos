# Chaos Light — ESP32-C3 Smart LED, OLED & Mochi Touch Studio

**Chaos Light** is an all-in-one firmware and web studio for the **ESP32-C3 SuperMini** that turns an addressable WS2812B LED strip, a **1.3" SH1106 128×64 I2C OLED**, a **top capacitive touch sensor (`TTP223`)**, a **push button / joystick**, and a **LiPo battery divider** into a desk ambient lamp, interactive desk pet (**Mochi**), Desk Clock, and WLED/DDP-compatible sync node.

- **Zero external server dependencies:** Gzipped Web Studio UI served directly from ESP32-C3 flash (`http://chaos-light.local/`).
- **Offline Bluetooth LE Control:** Built-in BLE GATT server (`Chaos Light`) paired with [`ble_remote.html`](../ble_remote.html) for phone/laptop control without Wi-Fi.
- **Interactive Desk Pet (`Mochi`):** Pet the top touch sensor to make Mochi blush, bounce, purr, and float pixel hearts on the OLED — even popping up temporarily over clocks or light cards.

---

## Documentation Index

| Document | Contents |
|---|---|
| [User Manual](docs/USER_MANUAL.md) | Web Studio guide, 18 scenes, Zones, Pixel Painter, Mochi petting, Touch/Button gestures, 7 OLED pages, Music/Screen sync & timers |
| [Hardware & Wiring Guide](docs/HARDWARE_WIRING.md) | ESP32-C3 SuperMini pinout diagrams, SH1106 OLED, WS2812B strip, `TTP223` touch sensor, LiPo battery + `1:1` divider on `GPIO 0`, troubleshooting |
| [API & Firmware Reference](docs/API_REFERENCE.md) | HTTP REST `/api/*`, WLED `/json/*`, WebSocket `:81`, UDP `21324` & `4048` (DDP), BLE GATT UUIDs, NVS keys, build & flash workflow |

---

## Key Features

- **18 Built-in LED Scenes** + Speed, Intensity/Spread, Reverse, Mirror Center, 3-Stop Gradients, and per-pixel **Pixel Painter** (`MAX_LEDS = 300`, `DEFAULT_LED_COUNT = 59`).
- **3-Zone Split Mode:** Control Left, Center, and Right strip segments independently with per-zone color & power toggles.
- **6 Persistent Presets & Auto-Cycle Playlist:** Warm Cozy, Focus, Aurora, Sunset, Night, and Party.
- **7-Page 128×64 SH1106 OLED UI** with a compact top status bar (`5-bar RSSI`, `HH:MM:SS` with seconds or active Timer/Pomodoro countdown, `Battery %` gauge, and page dots):
  1. **Light Card** (Active mode, ON/OFF pill, brightness bar, IP address)
  2. **7 Clock Watchfaces** (Digital Bold, Analog Dial, Split-Flap Cards, Pure Minimal, Classy Dress, Cyber Telemetry HUD, Big Stack Digital)
  3. **5 Companion Faces + Petting** (Kawaii Mochi with Awake/Sleep/Petted states, Cyber Visor, Wink & Hearts, Retro Focus Bot, Cozy Kitty)
  4. **8 Ambient Animations** (3D Starfield Warp, Matrix Rain, Ocean Waves & Fireflies, 3D Orbit Cube, Stickman Hurdles, Retro Pong Rally, Fireworks Burst, 3D DNA Helix)
  5. **24-Bar Strip Spectrum Visualizer**
  6. **Quick-Connect QR Card** (Scannable Wi-Fi IP or SoftAP onboarding QR + BLE status)
  7. **13-Item On-Device Setup Menu** (`OLED Bri`, `LED Bri`, `LED Pwr`, `React`, `AutoCyc`, `Saver`, `SvrType`, `Invert`, `Flip180`, `Header`, `Toasts`, `Input`, `Touch`)
- **Top Capacitive Touch (`GPIO 6`) & Unified Button (`GPIO 5`):**
  - Hold/stroke `TTP223` (`>= 450 ms`) to continuously pet & purr Mochi (or dim LEDs / start 30m sleep timer / step pages).
  - Customizable `1x` Tap (default `Smart`: pets Mochi on Companion/Saver, toggles LEDs elsewhere) and `2x` Double Tap (default `Next Scene`).
- **Smart Sync & Desk Automations:**
  - **Live Audio Reactive** (Built-in Beat Synth or Mic via browser WebSocket `:81`) and **Screen Ambilight**.
  - **SignalRGB / Hyperion / LedFX / Home Assistant** support via **WLED JSON**, **WLED UDP (`21324`)**, and **DDP (`4048`)**.
  - **Pomodoro (`25m / 5m`)**, **Sleep Timer**, **Sunrise Wake Alarm**, **Daily On/Off Schedule**, and **BLE Proximity Auto-Wake**.

---

## Web Studio Screenshots

| Light Control & Presets | Pixel Painter & 3-Stop Gradient | Scenes & Motion | 3-Zone Split |
| :---: | :---: | :---: | :---: |
| ![Light Tab](docs/images/web_light.png) | ![Pixel Painter](docs/images/web_painter.png) | ![Scenes Tab](docs/images/web_scenes.png) | ![Zones Tab](docs/images/web_zones.png) |

| OLED Studio | Sync & Automation | Hardware Setup & Telemetry | Offline BLE Remote |
| :---: | :---: | :---: | :---: |
| ![OLED Tab](docs/images/web_oled.png) | ![Sync Tab](docs/images/web_sync.png) | ![Setup Modal](docs/images/web_setup.png) | ![BLE Remote](docs/images/web_ble_remote.png) |

*(Tip: `ble_remote.html` lives alongside this sketch at [`../ble_remote.html`](../ble_remote.html) and works completely offline in Chrome / Edge / Bluefy via Web Bluetooth.)*

---

## OLED Screen Screenshots (128×64 SH1106)

### Core OLED Pages

| Page 0: Light Card | Page 1: Digital Clock | Page 2: Mochi (Awake) | Touch Petting Reaction |
| :---: | :---: | :---: | :---: |
| ![OLED Card](docs/images/oled_page0_card.png) | ![OLED Clock](docs/images/oled_page1_clock.png) | ![OLED Mochi](docs/images/oled_page2_mochi.png) | ![Mochi Petting](docs/images/oled_mochi_pet.png) |

| Page 4: 24-Bar Strip Spectrum | Page 5: Quick-Connect QR | Page 6: On-Device Setup Menu |
| :---: | :---: | :---: |
| ![OLED Spectrum](docs/images/oled_page4_spectrum.png) | ![OLED QR](docs/images/oled_page5_qr.png) | ![OLED Setup](docs/images/oled_page6_setup.png) |

### Full Galleries (Watchfaces, Companion Faces & Ambient Animations)

#### 7 Clock Watchfaces (Page 1)
![7 Watchfaces Grid](docs/images/oled_watchfaces_grid.png)

#### 5 Companion Faces & Mochi States (Page 2)
![Companion Faces Grid](docs/images/oled_faces_grid.png)

#### 8 Ambient Animations (Page 3)
![8 Ambient Animations Grid](docs/images/oled_anims_grid.png)

---

## Hardware Pinout Summary (ESP32-C3 SuperMini)

| Subsystem | Module / Signal | ESP32-C3 GPIO | Notes |
|---|---|---|---|
| **LED Strip** | WS2812B `DIN` | `GPIO 2` | `DEFAULT_LED_PIN 2` (`5V` power, `GRB` / configurable) |
| **OLED Display** | SH1106 I2C `SDA` | `GPIO 3` | Powered from `3.3V`, auto-detects `0x3C` / `0x3D` |
| **OLED Display** | SH1106 I2C `SCL` | `GPIO 4` | I2C clock (`400 kHz`) |
| **Push Button** | `SW` (active LOW) | `GPIO 5` | `INPUT_PULLUP`, connect other leg to `GND` |
| **Top Touch Sensor** | `TTP223` `I/O` | `GPIO 6` | Powered from `3.3V`, `INPUT_PULLDOWN`, auto idle calibration |
| **Battery Monitor** | `1:1` Divider Midpoint | `GPIO 0` | Two equal resistors (e.g. `100kΩ` + `100kΩ`) between `Vbat/Out+` and `GND` |
| **Reserved** | Built-in Blue LED | `GPIO 8` | Left untouched by firmware |

> **Full Schematics & LiPo Battery Divider Details:** See [Hardware & Wiring Guide](docs/HARDWARE_WIRING.md).

---

## Quick Start (Build & Flash)

### 1. Required Arduino Libraries
- `Adafruit GFX Library` (with `FreeSansBold9pt7b`, `FreeSansBold12pt7b`, `FreeSansBold18pt7b`)
- `Adafruit SSD1306` (base canvas buffer for custom `SH1106` page flush)
- `Adafruit NeoPixel`
- `WebSockets` (`WebSocketsServer`)
- ESP32 Arduino Core (`esp32:esp32` with `ESP32-C3` support)

### 2. Compile & Upload via `arduino-cli`
```bash
arduino-cli compile --upload -p /dev/ttyACM0 \
  --fqbn esp32:esp32:nologo_esp32c3_super_mini:PartitionScheme=no_ota,FlashMode=dio \
  /home/chaos/coding/esp32/c3-mini/c3_light_studio
```

> **Partition Note:** Use `PartitionScheme=no_ota` (`2 MB` app partition). Typical build uses `~1.55 MB` (`73%` flash) and `~49 KB` (`15%` RAM).

### 3. First Boot & Connection
1. Open the Serial Monitor (`115200 baud`) or look at **OLED Page 0 / Page 5 (QR)** for the assigned IP address.
2. On boot, firmware tries configured Wi-Fi networks (`DEFAULT_SSIDS` in [`config.h`](config.h) or your custom saved SSID).
3. If no Wi-Fi network is reachable within `10s`, it starts fallback SoftAP **`Chaos-Light`** (password **`12345678`**) at **`http://192.168.4.1/`**.
4. Once on your Wi-Fi network, visit **`http://chaos-light.local/`** (mDNS) or scan the QR code on OLED Page 5.
