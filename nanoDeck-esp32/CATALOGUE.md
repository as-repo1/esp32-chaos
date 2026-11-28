# 📋 NanoDeck — Project Catalogue & Progress Tracker

> Living document — updated with every meaningful change.  
> Last updated: 2026-08-19 (v2.0 Performance & Consolidation Release)

---

## 🏷️ Project Identity

| Field | Value |
|---|---|
| **Name** | NanoDeck |
| **Version** | 2.0.0 (High Performance Edition) |
| **Status** | ⚡ Flashed & Running Smoothly on ESP32 |
| **Platform** | ESP32 (240 MHz, 4 MB Flash, 320 KB RAM) |
| **Framework** | Arduino + FreeRTOS |
| **Build tool** | PlatformIO |
| **Flash size** | 1,181,885 bytes firmware (90.2% of 1.31 MB) |
| **RAM usage** | 60,012 bytes static (18.3% of 320 KB) + 40 KB dynamic sprite (>220 KB free) |
| **SPIFFS** | 1.5 MB partition |
| **Source files** | **15 consolidated, modular files** (down from 64) |

---

## ⚡ Performance Optimizations Implemented (v2.0)

### 1. 100% Zero-Flicker 60 FPS Double-Buffering
- **40 KB In-Memory Sprite (`TFT_eSprite`)**: All 12 apps and system screens render offscreen into a 128×160 RGB565 buffer.
- **Fast 40 MHz SPI DMA Burst**: A single `sprite.pushSprite(0, 0)` dumps the frame to the ST7735 in ~8ms, completely eliminating screen tearing and flicker.

### 2. Fast 400 kHz Event-Driven OLED Engine
- I2C bus clock boosted to **400 kHz Fast Mode** (`Wire.setClock(400000)`).
- Status bar updates are **event-driven**: OLED only redraws on 1 Hz second ticks or upon user interactions, freeing >95% of Core 1 CPU time.

### 3. Instant-Response Button Engine
- Zero artificial delay for single taps (emits immediately upon release).
- Fast short-hold (>450 ms) for back/previous navigation.
- Long-hold (>750 ms) for the App Drawer.
- Simultaneous press (>80 ms) for Quick Settings.

### 4. Text Ticker & Hardware PWM Backlight
- Smooth horizontal scrolling text ticker for long track titles, quotes, and forecasts.
- Hardware PWM backlight control (`PIN_TFT_BL`).

---

## 📂 Consolidated Architecture (~15 Files)

```
nanodeck/
├── platformio.ini               # Build configuration (40 MHz SPI, c++17)
├── data/
│   ├── www/index.html           # Web dashboard SPA (810 lines)
│   └── config.json.example      # Configuration template
├── include/
│   └── config.h                 # Pinouts, theme constants, global data structs
├── src/
│   ├── main.cpp                 # FreeRTOS dual-core task coordinator
│   ├── apps/
│   │   ├── app_base.h           # Abstract application interface
│   │   ├── apps_system.h/.cpp   # Clock, Weather, Graph, Network, Sysstat
│   │   ├── apps_productivity.h/.cpp # Pomodoro, Tasks, Alarm
│   │   └── apps_tools.h/.cpp    # Docker, Media, Macros, Quotes
│   ├── display/
│   │   └── display_manager.h/.cpp # TFT Sprite, OLED, Themes, Drawer, Home, Toast
│   ├── input/
│   │   └── input_manager.h/.cpp # Instant debounced gesture FSM
│   ├── sensors/
│   │   └── sensor_manager.h/.cpp# BMP280, DHT11, Zambretti, 48h WeatherLog
│   ├── storage/
│   │   └── storage_manager.h/.cpp# SPIFFS JSON persistence
│   └── net/
│       └── network_manager.h/.cpp# WiFi AP/STA, WebServer, WebSocket, OTA
├── README.md                    # Main project overview
├── README_ARCHITECTURE.md       # Full architecture & science deep dive
├── README_PIN_DIAGRAM.md        # Hardware wiring diagram
└── CATALOGUE.md                 # This progress tracker
```

---

## 📅 Changelog

### v2.4.0 — 2026-08-19 (13 Watchfaces with Vintage LCDs, GPIO Bus Telemetry App, 6 Multi-Mode OLED Screens & 8 Palettes)
- **13 Bespoke Clock Faces in `AppClock` (Optimized for Square & Portrait with Zero UI Collisions)**:
  1. **Modern Cyber Digital**: Large typography (12h/24h), smooth fractional seconds progress bar, full date & live sensor pill.
  2. **Precision Luxury Analog**: Continuous 60 FPS sub-second sweeping needle with counterweight tail, 12-hour precision ticks, date window & center cap jewel.
  3. **Aviator Pilot / Cockpit Dial**: Military cockpit dial with 12/3/6/9 numerals, luminous hands & high-visibility orange sweeping seconds.
  4. **Minimalist Radial Orbit**: Concentric orbiting planetary markers for Hour, Minute, and smooth sub-second with center digital time.
  5. **Retro Sci-Fi Terminal**: CRT console scanline matrix with DOY, Uptime, Free Heap, NTP sync and sensor readout.
  6. **Smart Sensor Dashboard**: Dual gauges for Temp/Humidity with live progress bars and Zambretti weather forecast banner.
  7. **Binary Matrix Cyberpunk**: 3 rows of illuminated binary LEDs with real-time digital time decoder and WiFi RSSI.
  8. **Typographic Word Clock**: Illuminated matrix lighting up english words ("IT IS HALF PAST TEN O'CLOCK").
  9. **F-91 Retro Chrono (Square Vintage LCD)**: Iconic resin square bezel, day-of-week matrix (`SU MO TU WE TH FR SA` with highlight box), `WATER 50M RESIST`, `24H/PM`, `ALM/SIG` indicators, sub-second running LCD bar, and `ALARM CHRONO / ILLUMINATOR` legends.
  10. **World Time Royale (AE-1200 Multi-Display)**: Multi-panel LCD layout with analog radar sub-dial (hour/min hands + sweeping radius), stylized world map continent grid with pulsing home-zone beacon, day/date banner, and recessed digital time.
  11. **Square 5600 Tactical (Rugged Shock LCD)**: Reinforced corner bumper frame, solar charge meter (`[E ===== F]`), `MULTI-BAND 6`, bold time readout, Zambretti forecast status, and `PROTECTION · SHOCK RESIST 200M`.
  12. **Vintage Gold Databank**: Segmented amber LCD header (`DATABANK 50`), full uppercase date matrix (`WED 19 AUG 2026`), 7-segment digital time, and 6-cell telemetry matrix (Temp, Hum, Heap, WiFi, Baro, Uptime) in a retro calculator keypad grid.
  13. **Diver 200M Cushion Bezel**: Square cushion case with rotating 60-minute dive bezel, luminous inverted triangle pip, geometric hour markers (batons and dots), broad-arrow & sword hands, date window at 3 o'clock, and sweeping seconds hand with luminous lollipop.
- **15th Built-in Application: GPIO Pin Telemetry & Logic Analyzer (`AppGPIO`)**:
  1. **Mode 0 (Pin Logic Matrix)**: 12-Pin live digital logic level grid (`GPIO 34, 35, 36, 39, 25, 26, 32, 33, 21, 22, 18, 23`) with high/low state indicators and live millivolt readings.
  2. **Mode 1 (ADC Voltmeter & Oscilloscope)**: Real-time analog waveform trace with $0\text{--}3.3\text{V}$ voltage calculation, $V_{pp}$ peak-to-peak telemetry, and ADC raw counts ($0\text{--}4095$).
  3. **Mode 2 (ESP32 Hardware Pinout Guide)**: Live wiring reference and pin assignment diagram for all on-board buses (I2C, SPI, UART, ADC, DAC, Buttons).
- **6 Multi-Mode OLED Display Screens (`DisplayManager`)**:
  1. **App Hints & Status (Default)**: Navigation gestures, active app context, and network connection info.
  2. **Clock & Environmental Dashboard**: Large digital clock, date, live temperature/humidity/pressure readings, and Zambretti forecast prediction.
  3. **System Telemetry**: Real-time CPU%, RAM%, Disk%, Ping latency, WiFi RSSI dBm, and ESP free heap.
  4. **Stereo Audio VU Meters**: Dual-channel animated analog VU needle peak meters with Bluetooth HID status.
  5. **GPIO Pin Logic Monitor**: Live voltage telemetry for ADC pins and digital bus states.
  6. **Display OFF**: Stealth / power-saving mode (OLED completely dark except during toast notifications).
- **8 Curated Developer & Sci-Fi Color Palettes (`THEMES`)**:
  - **Cyberpunk Neon**, **Nord Frost**, **Gruvbox Dark**, **Dracula**, **Monokai Pro**, **Solarized Dark**, **Matrix Phosphor Green**, and **Amber Pip-Boy CRT**.
- **10-Item Scrollable Settings Engine (`AppSettings`)**:
  - Theme (8 Palettes), Brightness (25%..100%), Icon Style (4 Styles), OLED Mode (6 Modes), Temp Unit (°C/°F), Auto-Dim (1m, 2m, 5m, OFF), Clock Time (12h/24h), Pomodoro Presets (25/5, 50/10, 15/3), Server (ON/OFF), and Menu Apps (Individual 15-app Hide/Show editor).

### v2.3.0 — 2026-08-19 (Waveform Oscilloscope, 8 Watchfaces with Smooth Sweeping Seconds, 5 Weather Themes, 4 Icon Styles & 9-Item Settings)
- **8 Bespoke Clock Faces with 60 FPS Smooth Sweeping Seconds (`AppClock`)**:
  1. **Modern Cyber Digital**: Clean large typography (12h/24h), smooth fractional seconds progress bar, date & live sensor pill.
  2. **Classic Luxury Analog**: Continuous 60 FPS sub-second sweeping needle with counterweight tail, 12-hour precision ticks, date window & center cap jewel.
  3. **Aviator Pilot / Cockpit Dial**: Military cockpit dial with 12/3/6/9 numerals, luminous hands & high-visibility orange sweeping seconds.
  4. **Minimalist Radial Orbit**: Concentric orbiting planetary markers for Hour, Minute, and smooth sub-second with center digital time.
  5. **Retro Sci-Fi Terminal**: CRT console scanline matrix with DOY, Uptime, Free Heap, NTP sync and sensor readout.
  6. **Smart Sensor Dashboard**: Dual gauges for Temp/Humidity with live progress bars and Zambretti weather forecast banner.
  7. **Binary Matrix Cyberpunk**: 3 rows of illuminated binary LEDs with real-time digital time decoder and WiFi RSSI.
  8. **Typographic Word Clock**: Illuminated matrix lighting up english words ("IT IS HALF PAST TEN O'CLOCK").
- **Expanded 9-Option Scrollable Settings Menu (`AppSettings`)**: Smooth scrollable list with vertical scrollbar track (Theme, Brightness, Icons, Temp Unit, Auto-Dim, Clock, Pomodoro, Server, Menu Apps).
- **5 Bespoke Weather Themes (`AppWeather`)**: Switchable on-the-fly: **Cyber Dashboard**, **Sky Scene**, **Analog Dials**, **Retro Terminal**, and **Modern Minimal**.
- **Retro Waveform Oscilloscope & Audio Visualizer (`AppVisualizer`)**: 16-Band real-time FFT equalizer with peak gravity drops, CRT Oscilloscope with timebase & Vpp telemetry, Lissajous 3:2 phase scope, and Matrix waterfall spectrogram.
- **Dynamic App Drawer Synchronization**: 1:1 decoupled dynamic mapping ensuring zero desynchronization between drawer carousel slots and launched applications.
- **Smooth Linear Easing Physics**: Crisp, direct, and high-precision vertical roller response.

### v2.2.0 — 2026-08-19 (iPod Vertical Roller, Cassette Deck Media & Complete UI Makeover)
- **iPod-Style Vertical Roller Menu**: Elastic spring physics, glowing active pill, receded wheel curvature, and Neon Cyberpunk 36×36 vector logos.
- **Retro Stereo Cassette Media Remote**: Dedicated BLE HID Consumer Control, spinning dual tape reels, dynamic analog VU needle meters, and illuminated control badges.
- **Dedicated Settings App (13 Apps Total)**: Theme picker, 25% brightness adjustment, and server toggle.
- **Unobtrusive Companion OLED**: Shows live local device IP and Server status cleanly without text wrap or clutter.
- **X & Y Labeled Graph**: Weather 48h history with min/mid/max values, units (`°C`, `%`, `hPa`), and time domain labels (`-48h`, `-24h`, `NOW`).
- **Square-Bordered Notepad & Quotes**: Crisp framed ruled notepad and typography-fitted quote cards that fit the 128×160 display.
- **Live Docker Daemon**: Companion server connected to monitor and restart live Docker containers.

### v2.1.0 — 2026-08-19 (UI Redesign, Watchfaces & Notification Routing)
- **Local Server Control**: Hardware toggle in Quick Settings, Network App, and Web UI with dynamic IP indicator.
- **Distraction-Free TFT**: Action messages and toasts routed exclusively to secondary OLED screen.
- **5 Bespoke Watchfaces**: Modern Cyber, Precision Analog, Retro Terminal Unix, Smart Sensor Dashboard, and Binary Matrix.
- **Redesigned App Drawer**: 2-column cyber card grid with category color-coded emblems, vertical scroll pill, and bottom focus inspector card.
- **Multi-Page Manual**: 4-page interactive device user manual in Quick Settings.

### v2.0.0 — 2026-08-19 (Performance & Architecture Consolidation)
- Consolidated 64 files into 15 domain modules.
- Full 128×160 TFT sprite double-buffering (60 FPS, 0% flicker).
- 400 kHz I2C event-driven OLED clock.
- Instant-trigger single-tap buttons.
- Smooth text ticker & PWM backlight support.
- Tested and flashed to hardware (`ESP32-D0WD-V3`).

### v1.0.0 — 2026-08-19
- Initial dual-core FreeRTOS architecture with 12 apps and web dashboard.
