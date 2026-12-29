<div align="center">

# ⚡ NanoDeck

**A dual-display ESP32 smart desk companion with a mini-OS navigation model,  
ambient weather intelligence, macro controls, and a full web dashboard.**

![Version](https://img.shields.io/badge/version-1.0.0-ff00ff?style=flat-square)
![Platform](https://img.shields.io/badge/platform-ESP32-00ffff?style=flat-square)
![Framework](https://img.shields.io/badge/framework-Arduino%20%2B%20FreeRTOS-ffe000?style=flat-square)
![License](https://img.shields.io/badge/license-MIT-7878a0?style=flat-square)

</div>

---

## 🧠 What Is NanoDeck?

NanoDeck is a palm-sized, open-source desk companion built on an ESP32 microcontroller. It runs a custom **mini-OS** across two displays simultaneously — a 1.8" colour TFT (ST7735) and a 0.96" monochrome OLED (SSD1306) — controlled by just two mechanical switches through a gesture state machine.

It bridges your physical desk with your digital world:

- 🌩️ **Local weather intelligence** — real-time temperature, humidity, barometric pressure, and a [Zambretti algorithm](#-zambretti-storm-forecasting) storm forecast
- 📈 **Historical weather graphs** — 48-hour sensor log with labeled X/Y-axes, units, and min/mid/max telemetry
- ⏱️ **Pomodoro focus timer** — animated ring progress, work/break phases
- 📝 **Square Notepad Checklist** — ruled notepad deck with checkboxes, persisted to SPIFFS
- 💻 **System stats** — CPU, RAM, disk, network pulled from your local server daemon
- 🐋 **Docker monitor** — live container status, scroll list, restart via button
- 📼 **Bluetooth Media Remote** — standalone BLE HID Consumer Control with Retro Stereo Cassette Deck UI, spinning reels & dual VU meters
- 🎚️ **Waveform Oscilloscope & Visualizer** — 16-band FFT spectrum analyzer, CRT dual-harmonic oscilloscope, and Lissajous phase scope
- ⚙️ **Settings & Menu Manager** — on-device Theme selector, Brightness adjustment, Local Server toggle, and App Drawer visibility customizer
- ⌨️ **Macro deck** — 6 HTTP-POST shortcuts to any local or remote endpoint
- ⏰ **Alarm** — set via button scroll, fires toast notification
- 💬 **Quotes & Inspiration** — framed square cards with rotating motivational messages

---

## 🔌 Hardware

| Component | Module | Interface | GPIO |
|---|---|---|---|
| Colour TFT | ST7735 128×160 | SPI | MOSI=13, CLK=14, CS=15, DC=16, RST=17 |
| OLED | SSD1306 128×64 | I²C | SDA=21, SCL=22 (addr 0x3C) |
| Barometric | BMP280 | I²C | SDA=21, SCL=22 (addr 0x76/0x77) |
| Temp/Humid | DHT11 | 1-Wire | GPIO 4 |
| Left switch | SPST | INPUT_PULLUP | GPIO 25 |
| Right switch | SPST | INPUT_PULLUP | GPIO 26 |

**Power:** All peripherals on 3.3 V; total draw ~120 mA from USB 5 V.

See [`README_PIN_DIAGRAM.md`](README_PIN_DIAGRAM.md) for the full wiring schematic.

---

## 🏗️ Architecture Overview

```
┌─────────────────────────────────────────────────────────────┐
│                    ESP32 Dual-Core 240 MHz                  │
│                                                             │
│  ┌──────────────────────┐   ┌─────────────────────────────┐ │
│  │  CORE 0 — Network    │   │  CORE 1 — Hardware/Display  │ │
│  │                      │   │                             │ │
│  │  WiFiManager         │   │  taskDisplay (20 fps)       │ │
│  │  HttpClient          │   │  taskSensors (10 s)         │ │
│  │  AsyncWebServer      │   │  taskInput   (5 ms)         │ │
│  │  WebSocket /ws       │   │  TFT + OLED engines         │ │
│  │  OTA                 │   │  12 App modules             │ │
│  └──────────────────────┘   └─────────────────────────────┘ │
│                                                             │
│         FreeRTOS Queues + Mutexes (inter-core IPC)          │
└─────────────────────────────────────────────────────────────┘
```

See [`README_ARCHITECTURE.md`](README_ARCHITECTURE.md) for the deep-dive.

---

## 📡 Data Pipeline

```
DHT11 ──────────────────────────┐
BMP280 ─────────────────────────┤──► taskSensors ──► g_sensor (mutex)
                                │         │
                                │         └──► WeatherLog (SPIFFS ring buffer)
                                │
Local server (/api/sysstat) ────┤
Local server (/api/media)   ────┤──► taskNetwork ──► g_sysstat / g_media / g_net
Local server (/api/docker)  ────┤
Local server (/api/ping)    ────┘
                                         │
                             ┌───────────┘
                             ▼
                      taskDisplay (Core 1)
                             │
               ┌─────────────┴─────────────┐
               │                           │
           TFT ST7735                  OLED SSD1306
      (App content / UI)          (Always-on status bar)
```

---

## 🚀 Quick Start

### 1. Clone & Setup
```bash
git clone <repo>
cd nanodeck
cp data/config.json.example data/config.json
# Edit data/config.json — set your SSID, password, server IP
```

### 2. Build & Flash
```bash
pio run -t upload       # flash firmware (~1.1 MB)
pio run -t uploadfs     # flash SPIFFS (web dashboard + config)
```

### 3. Open Web Dashboard
Find the device IP from your router's DHCP leases, or watch serial:
```bash
pio device monitor --baud 115200
```
Then open `http://<device-ip>/` in your browser.

### 4. Configure Your Local Server
Add these endpoints to your server at `192.168.1.12:8080`:

```
GET  /api/sysstat  → {"cpu":12.4,"ram":45.2,"disk":60.1,"rxKbps":150,"txKbps":80}
GET  /api/media    → {"title":"Song","artist":"Artist","playing":true,"position":60,"duration":240}
GET  /api/docker   → [{"name":"nginx","status":"running"}]
GET  /api/ping     → {"pingLocal":2,"pingNet":18}
POST /api/media/toggle | /api/media/next | /api/media/prev
POST /api/docker/{name}/restart
```

---

## 🕹️ Button Reference

| Gesture | Action |
|---|---|
| Left — single tap | Navigate forward / scroll down |
| Left — double tap | Navigate backward / scroll up |
| Right — single tap | Context action (confirm / toggle / trigger) |
| Right — long press | Open **App Drawer** (from anywhere) |
| Both simultaneously | Open **Quick Settings** (theme, brightness, WiFi, About) |

---

## 🎨 Themes

| Theme | Primary | Secondary | Vibe |
|---|---|---|---|
| **Cyberpunk** | Neon magenta | Neon cyan | Dark, electric |
| **Nature** | Leaf green | Warm amber | Organic, calm |
| **Minimal** | Near-white | Cool blue | Clean, focused |
| **Retro** | Amber | Phosphor green | CRT terminal |

Change via **Quick Settings** (both-button) or the web dashboard.

---

## 📐 Science & Math

See [`README_ARCHITECTURE.md`](README_ARCHITECTURE.md) for:
- Zambretti Forecasting Algorithm (Z-score formulation + lookup table)
- Gesture FSM timing model
- FreeRTOS dual-core IPC design
- SPIFFS circular buffer layout
- RGB565 colour space and theme palette math

---

## 📦 Project Structure

```
nanodeck/
├── platformio.ini          # Build config + library deps
├── data/
│   ├── www/index.html      # Web dashboard SPA (810 lines)
│   └── config.json.example # WiFi / server config template
├── include/
│   └── config.h            # Pins, themes, shared data structs
├── src/
│   ├── main.cpp            # FreeRTOS task setup
│   ├── themes.cpp          # RGB565 theme palette definitions
│   ├── apps/               # 12 app modules
│   ├── display/            # TFT + OLED engines + AppBase
│   ├── input/              # Button gesture FSM
│   ├── net/                # WiFi, HTTP client, web server, WebSocket
│   ├── sensors/            # BMP280, DHT11, Zambretti
│   ├── storage/            # SPIFFS config + weather log
│   ├── system/             # Boot screen, OTA
│   └── ui/                 # App drawer, home screen, toast, quick-settings
├── README.md               ← you are here
├── README_ARCHITECTURE.md  # Deep-dive: math, pipelines, FSMs
├── README_PIN_DIAGRAM.md   # Hardware wiring schematic
└── CATALOGUE.md            # Living progress tracker
```

---

## 📜 License

MIT — use it, mod it, build it, sell it. Attribution appreciated.

### Version 1.1.0 Updates
- **Web UI Overhaul:** A brand-new Single Page App (SPA) dashboard hosted directly from flash memory. Features live WebSocket sensor updates, CPU/RAM progress bars, a Quotes editor, and a File Uploader.
- **E-Reader App:** A new `AppReader` allows you to upload `.txt` files via the Web UI and read them page-by-page on the NanoDeck's TFT display.
- **Dynamic QR Codes:** The Network app now generates scan-able QR codes right on the TFT for easy connection to the Web UI.
- **Live System Graphs:** The System Monitor now features a togglable page showing a unified, scrolling line-graph of CPU and RAM usage.
- **Full-Screen Weather Graphs:** Long-press to expand environmental graphs to fill the entire screen.
- **Polished UI:** Fixed OLED toast wrapping, dynamic quote loading from SPIFFS, and improved Settings menu readability with a highlight cursor.
