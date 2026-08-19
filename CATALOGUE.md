# 📋 NanoDeck — Project Catalogue & Progress Tracker

> Living document — updated with every meaningful change.  
> Last updated: 2026-08-19

---

## 🏷️ Project Identity

| Field | Value |
|---|---|
| **Name** | NanoDeck |
| **Version** | 1.0.0 |
| **Status** | ✅ v1.0 Complete — Flashed & Running |
| **Platform** | ESP32 (240 MHz, 4 MB Flash, 320 KB RAM) |
| **Framework** | Arduino + FreeRTOS |
| **Build tool** | PlatformIO |
| **Flash size** | 1,141,945 bytes firmware (87% of 1.31 MB) |
| **RAM usage** | ~54 kB static (16.5% of 320 KB) |
| **SPIFFS** | 1.5 MB partition |
| **Source files** | 64 files |
| **Lines of code** | ~3,900 (C++ + HTML/JS) |

---

## ✅ Completed Features (v1.0.0)

### Foundation
- [x] PlatformIO project scaffold with all 10 library dependencies
- [x] `include/config.h` — all pin definitions, theme structs, shared global data structs
- [x] `src/main.cpp` — FreeRTOS dual-core task architecture (4 tasks across 2 cores)
- [x] `src/themes.cpp` — 4 themed colour palettes in RGB565

### Input System
- [x] Button gesture FSM (`mech_switch.cpp`) — debounce, single-tap, double-tap, long-press, simultaneous both-button

### Sensor Layer
- [x] BMP280 barometric pressure + altitude (I²C, auto-detect 0x76/0x77)
- [x] DHT11 temperature + humidity (1-wire, GPIO 4)
- [x] Zambretti storm forecasting (24-sample ring buffer, 3-formula Z-score, 26-state lookup)

### Storage Layer
- [x] SPIFFS JSON config (`config_store`) — WiFi, tasks, macros, alarm, theme, Pomodoro durations
- [x] SPIFFS circular binary weather log (`weather_log`) — 288 samples × 16 bytes = 48 hours @ 10-min intervals

### Display Layer
- [x] TFT engine (`tft_engine`) — TFT_eSPI wrapper, themed draw helpers (header, card, progress bar, bar graph)
- [x] OLED engine (`oled_engine`) — always-on status bar (time, WiFi RSSI, sensor summary, date)
- [x] `AppBase` abstract class — virtual dispatch for all apps

### System
- [x] Animated boot screen with phase-labelled loading bar (TFT) + version (OLED)
- [x] ArduinoOTA (hostname: `nanodeck`, LAN OTA + web OTA)

### Network Layer
- [x] WiFi manager — 15 s connect, AP fallback (`NanoDeck-Setup` / `nanodeck123`)
- [x] HTTP client — polls 4 local server endpoints every 10 s
- [x] AsyncWebServer — static SPIFFS serving, REST API (GET/POST config, sensors, macro, OTA)
- [x] WebSocket `/ws` — live sensor push every 2 s

### UI Layer
- [x] Home screen — big clock, weather widget, Pomodoro status, forecast badge
- [x] App drawer — 3-column icon grid, scrollable, auto-scroll to selection
- [x] Quick settings panel — theme cycle, brightness, WiFi status, version
- [x] Toast notification — non-blocking overlay, auto-dismiss

### Apps (12 total)
- [x] **Clock** — 2 watch faces (digital + retro LCD), seconds progress bar
- [x] **Weather** — live sensor readout, trend arrow, Zambretti forecast, humidity bar
- [x] **Graph** — multi-colour line chart (red=temp, blue=humid, green=pressure), 4 display modes
- [x] **Pomodoro** — ring arc animation, work/break phases, session counter, toast alerts
- [x] **Tasks** — scrollable checklist, check/uncheck, progress bar, saves to SPIFFS
- [x] **Sysstat** — CPU/RAM/disk bars, network throughput, ESP32 free heap
- [x] **Docker** — container list, colour-coded status dots, restart via right button
- [x] **Network** — RSSI bar, ping local/internet, MAC, server address
- [x] **Media** — track info, play/pause art, progress bar, HTTP controls (toggle/next/prev)
- [x] **Macros** — 2×3 tile grid, HTTP POST fire, icon + name per slot
- [x] **Alarm** — set hour/minute via button scroll, enable/disable, current time shown
- [x] **Quotes** — 8 built-in quotes, 30 s auto-cycle, dot pagination

### Web Dashboard (810 lines)
- [x] 4 themes synced with device (Cyberpunk, Nature, Minimal, Retro)
- [x] Live sensor cards (temp, humidity, pressure) with animated bars
- [x] CPU/RAM/disk progress bars
- [x] Canvas history chart (temperature, 50-sample rolling)
- [x] WebSocket live data (no page refresh)
- [x] Task manager — add/check/delete/save
- [x] Macro editor — icon, name, endpoint, active toggle per slot
- [x] Settings — WiFi, server IP/port, Pomodoro, brightness, theme
- [x] OTA firmware upload — drag-drop `.bin`, progress bar

### Documentation
- [x] `README.md` — project overview, quick start, hardware table, pipeline diagram
- [x] `README_ARCHITECTURE.md` — deep dive: dual-core design, Zambretti math, FSMs, RGB565, SPIFFS layout, power budget
- [x] `README_PIN_DIAGRAM.md` — complete pin mapping table + mermaid circuit schematic
- [x] `CATALOGUE.md` — this file

### DevOps
- [x] Git repository initialised
- [x] `.gitignore` — excludes `.pio/`, credentials (`data/config.json`)
- [x] `data/config.json.example` — safe placeholder config for new contributors

---

## 🔧 Known Issues / Technical Debt

| ID | Severity | Description | Fix ETA |
|---|---|---|---|
| #1 | Low | TFT_eSPI `TOUCH_CS` warning at compile time | Add `#define TOUCH_CS 0` to build flags |
| #2 | Low | `AppAlarm::check()` not wired into sensor task loop yet | Wire in taskSensors |
| #3 | Medium | Weather graph pointer-to-member approach may not work on all GCC versions | Refactor to lambda |
| #4 | Low | `AppQuotes` reads from SPIFFS `/quotes.json` not yet implemented — falls back to built-ins | Add SPIFFS quotes loader |
| #5 | Low | WiFi AP fallback config page not served (needs captive portal) | Phase 2 |

---

## 🗺️ Roadmap

### Phase 2 — Polished Features
- [ ] **Captive portal** — redirect all AP traffic to config page for zero-friction WiFi setup
- [ ] **MQTT subscriber** — subscribe to topics from Home Assistant / local broker
- [ ] **Pixel-art sprite system** — 16×16 px app icons loaded from SPIFFS
- [ ] **Custom watch face builder** — JSON-defined widget layout, editable via web dashboard
- [ ] **Holiday / seasonal modes** — auto-theme on Christmas, Diwali, etc. based on NTP date
- [ ] **OLED screensaver** — dim + animation after inactivity timeout (prevent burn-in)
- [ ] **Notification push API** — POST to `/api/notify` from PC/phone to show toast
- [ ] **Alarm sound** — PWM buzzer on unused GPIO when alarm fires

### Phase 3 — Hardware Expansion
- [ ] **3D-printable case** — wedge desk stand designed for dual-display layout
- [ ] **PWM backlight control** — connect TFT BL pin to GPIO for actual brightness control
- [ ] **MQ-135 air quality sensor** — CO₂/VOC reading, new app + home widget
- [ ] **Rotary encoder** — replace/augment two switches for faster scrolling

### Phase 4 — Ecosystem
- [ ] **Android companion app** — mirror device screen, push notifications
- [ ] **OTA auto-check** — poll GitHub releases for new firmware
- [ ] **Multi-device sync** — share tasks/alarms across multiple NanoDeck units on LAN

---

## 📚 Library Dependency Tree

```
TFT_eSPI @ 2.5.43          → TFT ST7735 display (SPI)
Adafruit SSD1306 @ 2.5.17  → OLED display (I²C)
  └─ Adafruit GFX Library  → drawing primitives
  └─ Adafruit BusIO        → I²C/SPI abstraction
Adafruit BMP280 @ 2.6.8    → barometric sensor (I²C)
  └─ Adafruit Unified Sensor
DHT sensor library @ 1.4.7 → temperature/humidity (1-wire)
  └─ Adafruit Unified Sensor
ESPAsyncWebServer @ 3.4.1  → async HTTP + WebSocket server
  └─ AsyncTCP @ 2.1.4      → non-blocking TCP (auto-dep)
ArduinoJson @ 7.4.3        → JSON serialisation/deserialisation
NTPClient @ 3.2.1          → NTP time sync
WiFi @ 2.0.0               → ESP32 built-in
SPIFFS @ 2.0.0             → ESP32 built-in
HTTPClient @ 2.0.0         → ESP32 built-in
Update @ 2.0.0             → ESP32 built-in OTA
ArduinoOTA @ 2.0.0         → ESP32 built-in OTA
```

---

## 📅 Changelog

### v1.0.0 — 2026-08-19
- **Initial release** — complete firmware + web dashboard
- All 12 apps implemented
- Dual-core FreeRTOS architecture
- Zambretti storm forecasting
- 48-hour weather log
- Full web dashboard with WebSocket live data
- OTA firmware update via web
- 4 named themes
- First flash: ESP32-D0WD-V3 rev3.1, MAC `08:a6:f7:6b:bf:58`
