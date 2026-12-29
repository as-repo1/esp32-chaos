# 🏛️ NanoDeck — Architecture, Pipelines & Science

A thorough reference covering the software architecture, data pipelines, mathematical algorithms, and design rationale behind every subsystem.

---

## Table of Contents

1. [Dual-Core FreeRTOS Architecture](#1-dual-core-freertos-architecture)
2. [Data Pipeline Overview](#2-data-pipeline-overview)
3. [Sensor Data Flow](#3-sensor-data-flow)
4. [Button Gesture State Machine](#4-button-gesture-state-machine)
5. [Navigation State Machine](#5-navigation-state-machine)
6. [Zambretti Storm Forecasting Algorithm](#6-zambretti-storm-forecasting-algorithm)
7. [Weather Log — Circular Buffer Design](#7-weather-log--circular-buffer-design)
8. [Display Rendering Architecture](#8-display-rendering-architecture)
9. [Theme Engine & RGB565 Colour Space](#9-theme-engine--rgb565-colour-space)
10. [Web Server & WebSocket Pipeline](#10-web-server--websocket-pipeline)
11. [SPIFFS Storage Layout](#11-spiffs-storage-layout)
12. [Inter-Core IPC Design](#12-inter-core-ipc-design)
13. [OTA Update Pipeline](#13-ota-update-pipeline)
14. [Power Budget](#14-power-budget)

---

## 1. Dual-Core FreeRTOS Architecture

The ESP32's two Xtensa LX6 cores run at 240 MHz. NanoDeck pins deterministic real-time work to **Core 1** and all network I/O (which has unpredictable latency) to **Core 0**.

```
                   ESP32 (240 MHz dual-core)
                          │
         ┌────────────────┴────────────────┐
         │                                 │
       CORE 0                           CORE 1
  (Network & Web)               (Hardware & Display)
         │                                 │
  ┌──────┴──────┐                 ┌────────┴────────┐
  │ taskNetwork │                 │  taskDisplay    │
  │  Priority 5 │                 │  Priority 6     │
  │  Stack 8kB  │                 │  Stack 8kB      │
  │             │                 ├─────────────────┤
  │ WiFiManager │                 │  taskSensors    │
  │ HttpClient  │                 │  Priority 4     │
  │ WebServer   │                 │  Stack 4kB      │
  │ WebSocket   │                 ├─────────────────┤
  │ OTA handle  │                 │  taskInput      │
  └─────────────┘                 │  Priority 7     │
                                  │  Stack 2kB      │
                                  └─────────────────┘
```

**Why this split?**
- WiFi radio operations (esp_wifi_*) internally use Core 0's event loop. Keeping all network work there avoids cross-core SPI/I²C contention.
- Display rendering must be glitch-free: Core 1 gets the highest-priority display task at 20 fps with no WiFi interruptions.
- `taskInput` runs at priority 7 (highest on Core 1) so button events are never delayed by rendering.

### Task priorities (FreeRTOS, higher = more urgent)

| Task | Core | Priority | Period |
|---|---|---|---|
| taskInput | 1 | 7 | 5 ms |
| taskDisplay | 1 | 6 | 50 ms (20 fps) |
| taskNetwork | 0 | 5 | 100 ms loop |
| taskSensors | 1 | 4 | 10 s reads |

---

## 2. Data Pipeline Overview

```
Physical World
      │
      ├── DHT11 (temp, humidity) ─────────────────────────────┐
      │                                                        │
      └── BMP280 (pressure, altitude) ──────────────────────► taskSensors
                                                               │
                                                    ┌──────────┤
                                                    │          │
                                            Zambretti FSM  WeatherLog
                                            (forecast)     (SPIFFS ring)
                                                    │
                                              g_sensor{} ◄─── mutex
                                                    │
Internet / LAN                                      │
      │                                             │
      ├── /api/sysstat ─────────────────────┐       │
      ├── /api/media   ─────────────────────┤       │
      ├── /api/docker  ─────────────────────┤─► taskNetwork ──► g_sysstat{}
      └── /api/ping    ─────────────────────┘       │           g_media{}
                                                    │           g_net{}
                                               g_netMtx         g_docker[]
                                                    │
                              ┌─────────────────────┘
                              │
                      taskDisplay (Core 1, 20 fps)
                              │
              ┌───────────────┼───────────────┐
              │               │               │
         NavState          BtnQueue      ThemeId
              │               │               │
      ┌───────┴──────┐  ┌─────┴─────┐   ┌─────┴─────┐
      │  App Modules │  │ ButtonFSM │   │  Palettes │
      │  (render())  │  │ (gestures)│   │  (RGB565) │
      └───────┬──────┘  └───────────┘   └───────────┘
              │
    ┌─────────┴──────────┐
    │                    │
TFT ST7735           OLED SSD1306
(colour app UI)      (always-on status bar)
```

---

## 3. Sensor Data Flow

### DHT11 — Capacitive/Resistive Sensing

The DHT11 uses a single-wire protocol. The host pulls the line low for 18 ms to trigger a read, then the sensor responds with 40 bits of data (8-bit humidity integer, 8-bit humidity decimal, 8-bit temp integer, 8-bit temp decimal, 8-bit checksum).

**Accuracy:** ±2 °C temperature, ±5% RH humidity.  
**Sampling rate:** Max 1 Hz; NanoDeck reads every 10 s to avoid self-heating.

### BMP280 — Piezoresistive Barometric Sensing

The BMP280 uses a piezoresistive MEMS sensor. Internal ADC measures raw pressure (`adc_P`) and raw temperature (`adc_T`). The chip applies a compensation formula using factory-calibrated trim parameters stored in OTP memory.

**Pressure compensation (simplified):**

```
var1 = t_fine - 128000
var2 = var1 * var1 * dig_P6 + (var1 * dig_P5 << 17) + (dig_P4 << 35)
p    = 1048576 - adc_P
p    = ((p - var2 / 4096) * 6250) / var1
p   += (dig_P9 * p/p + dig_P8) / 32768 * p / 32768 + dig_P7 / 16
```

Resulting pressure in Pa → divided by 100 → hPa (hectopascals).

**Altitude from pressure (hypsometric formula):**
```
h = 44330 × (1 − (P / P₀)^(1/5.255))
```
where P₀ = 1013.25 hPa (ISA standard sea-level pressure).

---

## 4. Button Gesture State Machine

Each button runs an independent FSM. The `BOTH` event is detected pre-FSM by monitoring both raw GPIOs simultaneously.

### Timing constants

| Constant | Value | Purpose |
|---|---|---|
| `DEBOUNCE_MS` | 50 ms | Noise rejection window |
| `DOUBLE_TAP_MS` | 350 ms | Max gap between taps for double |
| `LONG_PRESS_MS` | 700 ms | Hold duration for long-press |
| `BOTH_PRESS_MS` | 100 ms | Simultaneous window |

### FSM diagram (per button)

```
         IDLE
          │  raw falls (press start)
          │  [debounce check: now - lastRelease > 50ms]
          ▼
       PRESSED ──────────────────────────────────► LONG_FIRE
          │  (held > 700ms)                        (emit RIGHT_LONG)
          │  raw rises (release)
          ▼
     TAP_WAIT ──────────────────────────────────► EMIT_SINGLE
    (tapCount++)   (wait 350ms, no more presses)   (emit LEFT/RIGHT_SINGLE)
          │
          │  another press arrives within 350ms
          ▼
     DOUBLE_TAP ─────────────────────────────────► EMIT_DOUBLE
                                                   (emit LEFT_DOUBLE)
```

### BOTH simultaneous detection

```c
if (rawL && rawR) {
    if (bothStart == 0) bothStart = now;
    if (!bothFired && (now - bothStart >= BOTH_PRESS_MS)) {
        emit(BOTH);           // → Quick Settings
        bothFired = true;
        absorb both FSMs;     // prevent spurious single-taps
    }
}
```

---

## 5. Navigation State Machine

```
                    ┌─────────────────────────┐
                    │          HOME           │◄────────────────┐
                    │  (clock, weather, pomo  │                 │
                    │   widgets, forecast)    │                 │
                    └────────────┬────────────┘                 │
                                 │ RIGHT long-press              │
                    ┌────────────▼────────────┐                 │
                    │        DRAWER           │                 │
                    │  (3×N icon grid of      │                 │
                    │   12 apps, scrollable)  │                 │
                    └────────────┬────────────┘                 │
                                 │ RIGHT single (select)         │
                    ┌────────────▼────────────┐                 │
                    │         IN_APP          │─────────────────┘
                    │  (one of 12 apps        │  RIGHT long-press → drawer
                    │   renders TFT + OLED)   │  BOTH → quick settings
                    └─────────────────────────┘
                                 │ BOTH (from any state)
                    ┌────────────▼────────────┐
                    │     QUICK_SETTINGS      │
                    │  (theme, brightness,    │
                    │   WiFi, about)          │
                    └─────────────────────────┘
```

Button routing per state:

| State | LEFT_SINGLE | LEFT_DOUBLE | RIGHT_SINGLE | RIGHT_LONG | BOTH |
|---|---|---|---|---|---|
| HOME | widget cycle | — | — | → DRAWER | → QS |
| DRAWER | next icon | prev icon | open app | → HOME | → QS |
| IN_APP | app fwd | app back | app action | → DRAWER | → QS |
| QUICK_SETTINGS | next item | prev item | apply item | — | → HOME |

---

## 6. Zambretti Storm Forecasting Algorithm

The Zambretti Forecaster is a classical short-range weather prediction method published by Negretti & Zambra (1916). NanoDeck implements it digitally using a rolling 24-sample pressure buffer.

### Step 1 — Pressure Trend Detection

A 6-hour pressure delta is computed:

$$\Delta P = P_{\text{now}} - P_{\text{6h ago}}$$

| Condition | Threshold | Classification |
|---|---|---|
| Rising | ΔP > +1.5 hPa | Improving / building high |
| Falling | ΔP < −1.5 hPa | Approaching front / storm |
| Steady | −1.5 ≤ ΔP ≤ +1.5 hPa | Stable atmosphere |

NanoDeck uses a 24-sample ring buffer sampled every 10 minutes = **4 hours of history**. The buffer head (newest) minus tail (oldest) gives the delta.

### Step 2 — Z-Score Calculation

Three linear formulas map current absolute pressure (hPa) to a Zambretti index Z ∈ [1, 26]:

$$Z_{\text{falling}} = 127 - 0.12 \times P_{\text{now}}$$

$$Z_{\text{rising}}  = 185 - 0.16 \times P_{\text{now}}$$

$$Z_{\text{steady}}  = 144 - 0.13 \times P_{\text{now}}$$

These are linear approximations of the original analogue slide-rule scales, calibrated for mid-latitude temperate climates (roughly 30°–60° N/S). Accuracy degrades in tropical or polar regions.

### Step 3 — Forecast Lookup Table

Z is clamped to [1, 26] and mapped to a qualitative forecast:

| Z | Forecast | Z | Forecast |
|---|---|---|---|
| 1 | Settled Fine | 14 | Showery Bright Intervals |
| 2 | Fine Weather | 15 | Changeable, Mending |
| 3 | Fine, Becoming Less Settled | 16 | Rather Unsettled, Clearing |
| 4 | Fairly Fine, Showery Later | 17 | Unsettled, Probably Improving |
| 5 | Showery, Becoming Unsettled | 18 | Unsettled, Short Fine Intervals |
| 6 | Unsettled, Rain Later | 19 | Very Unsettled, Rain |
| 7 | Rain at Times, Worse Later | 20 | Stormy, Possibly Improving |
| 8 | Rain at Times, Very Unsettled | 21 | Stormy, Much Rain |
| 9 | Very Unsettled, Rain | 22–23 | Settled Fine / Fine Weather |
| 10–11 | Stormy | 24–26 | Fairly Fine → Showers |

### Accuracy & Limitations

- Horizon: reliable for 3–12 hours ahead
- Best for: temperate, mid-latitude locations
- Error sources: local topography, sea-proximity, fast-moving systems that aren't captured in a 4-hour window
- Not a replacement for NWP (Numerical Weather Prediction) models

---

## 7. Weather Log — Circular Buffer Design

### Record Layout (16 bytes each)

```
Offset  Size  Field
  0      4    uint32_t timestamp  (Unix epoch)
  4      4    float    temp       (°C)
  8      4    float    humidity   (%)
 12      4    float    pressure   (hPa)
```

### Circular Buffer Mechanics

```
WLOG_MAX_SAMPLES = 288 records
Buffer size = 288 × 16 = 4,608 bytes on SPIFFS

Capacity = 288 samples × 10 min = 2,880 min = 48 hours

Write pointer: _head (0..287)
Sample count:  _count (0..288)

Write:
  write record at _head
  _head = (_head + 1) % 288
  _count = min(_count + 1, 288)

Read (oldest → newest):
  start = (_head + 288 - _count) % 288
  for i in 0.._count:
    read index = (start + i) % 288
```

### Persistence

Two SPIFFS files:
- `/wlog.bin` — raw binary records
- `/wlog_meta.bin` — 4 bytes (head + count), written on every push

---

## 8. Display Rendering Architecture

### Dual-Display Role Split

```
TFT ST7735 (128×160 colour)          OLED SSD1306 (128×64 mono)
─────────────────────────────         ──────────────────────────
Main app content                      Always-on status bar
Changes with navigation               Never blanks
Per-app full renders                  Row 0-1: HH:MM:SS + WiFi RSSI bars
Themed colours                        Row 2:   temp / humidity / pressure
Pixel-art icons                       Row 3:   date
Animations (Pomodoro ring)            Row 4:   separator
Line charts (Graph app)               Row 5-7: button hint / app context
```

### Rendering Loop (taskDisplay, Core 1)

```
every 50 ms (20 fps cap):
  1. drain g_btnQueue (all pending events) → route to nav FSM
  2. switch(g_navState):
       HOME         → HomeScreen::render()
       DRAWER       → AppDrawer::render()
       IN_APP       → g_apps[i]->renderTFT(tft)
       QUICK_SETTINGS → QuickSettings::render()
  3. Toast::render(tft)           // overlays if active
  4. OledEngine::renderStatusBar() // always
  5. if IN_APP: g_apps[i]->renderOLED(oled)  // app-specific hints
  6. sleep remainder of 50ms frame budget
```

### AppBase Virtual Dispatch

Every app inherits `AppBase` and overrides what it needs:

```cpp
class AppBase {
  virtual void onEnter() {}              // called on navigation enter
  virtual void onExit()  {}              // called on navigation exit
  virtual void onButtonLeft(bool dbl) {} // false=single, true=double
  virtual void onButtonRight(bool lng){} // false=single
  virtual void renderTFT(TFT_eSPI&)  = 0;
  virtual void renderOLED(Adafruit_SSD1306&) {}
  virtual const char* getTitle()     = 0;
  virtual const char* getOledHint()  { return "< fwd  action >"; }
  virtual const char* getIconChar()  { return "?"; }
};
```

---

## 9. Theme Engine & RGB565 Colour Space

### RGB565 Encoding

TFT_eSPI uses 16-bit RGB565 colour: 5 bits red, 6 bits green, 5 bits blue.

```
Bit:  15 14 13 12 11 | 10  9  8  7  6  5 |  4  3  2  1  0
       R4 R3 R2 R1 R0   G5 G4 G3 G2 G1 G0   B4 B3 B2 B1 B0

RGB888 → RGB565:
  R = (r >> 3) & 0x1F    → 5 bits
  G = (g >> 2) & 0x3F    → 6 bits
  B = (b >> 3) & 0x1F    → 5 bits
  value = (R << 11) | (G << 5) | B
```

The macro `RGB565(r,g,b)` in `config.h` does this conversion at compile-time.

### Theme Palette Structure

Each theme defines 7 semantic colour roles:

| Role | Purpose |
|---|---|
| `bg` | Screen background |
| `primary` | Main accent (headers, values, selected items) |
| `secondary` | Secondary accent (units, sub-values) |
| `accent` | Alert / warning / falling trend |
| `text` | Main body text |
| `dim` | Subtitles, hints, inactive items |
| `surface` | Card / panel backgrounds |

Themes are defined in `src/themes.cpp` as a static `THEMES[4]` array, indexed by `ThemeId` enum. The active theme is accessed globally via `theme()` — an inline function returning `THEMES[g_activeTheme]`.

---

## 10. Web Server & WebSocket Pipeline

### AsyncWebServer Architecture

```
ESP32 (port 80)
│
├── GET  /              → serve SPIFFS /www/index.html
├── GET  /api/config    → serialize AppConfig → JSON response
├── POST /api/config    → parse JSON body → update g_cfg → save SPIFFS
├── GET  /api/sensors   → snapshot g_sensor → JSON
├── POST /api/macro     → validate idx → confirm (device fires separately)
├── POST /api/ota       → stream .bin → Update.write() → ESP.restart()
└── WS   /ws            → AsyncWebSocket
         │
         ├── onConnect  → push current sensor snapshot
         └── loop()     → broadcast every 2 s:
                          {temp, humidity, pressure, zambretti,
                           trend, cpu, ram, disk, theme}
```

### WebSocket Message Format (JSON)

```json
{
  "temp":     24.5,
  "humidity": 62.0,
  "pressure": 1012.3,
  "zambretti": "Fine Weather",
  "trend":    1,
  "cpu":      14.2,
  "ram":      43.1,
  "disk":     60.0,
  "theme":    0
}
```

The browser JS connects via `ws://<ip>/ws`, receives these messages every 2 s, and updates live UI elements + canvas chart without any page reload.

### OTA Upload Pipeline

```
Browser → POST /api/ota (multipart .bin stream)
              │
              ▼
         Update.begin(UPDATE_SIZE_UNKNOWN)
              │
              ▼ (chunked writes)
         Update.write(data, len)
              │
              ▼
         Update.end(true)  ← finalise + verify SHA
              │
              ▼
         ESP.restart()     ← hard reset, new firmware boots
```

---

## 11. SPIFFS Storage Layout

```
SPIFFS partition (1.5 MB default)
│
├── /config.json          ← AppConfig (WiFi, tasks, macros, alarm, theme)
├── /wlog.bin             ← 288 × 16 byte weather log records
├── /wlog_meta.bin        ← 4 bytes (head pointer + count)
└── /www/
    └── index.html        ← Full web dashboard SPA
```

SPIFFS has no wear-levelling per-file; writes are spread across free blocks automatically by the SPIFFS driver. `/wlog.bin` is the most frequently written file (every 10 min). At ~100,000 erase cycle lifetime and 288-block circular writes, theoretical lifetime ≈ **100,000 / (288 / flash_block_size)** ≫ device lifespan.

---

## 12. Inter-Core IPC Design

### Shared Structs + Mutexes

```
g_sensor   ← written by taskSensors (Core 1)
             read    by taskDisplay (Core 1) + web_server (Core 0)
             protected by g_sensorMtx

g_sysstat  ← written by taskNetwork/HttpClient (Core 0)
g_media    ← written by taskNetwork/HttpClient (Core 0)
g_net      ← written by taskNetwork/HttpClient (Core 0)
g_docker[] ← written by taskNetwork/HttpClient (Core 0)
             all protected by g_netMtx

g_cfg      ← written by ConfigStore (Core 0 web handler) + taskDisplay (QS)
             protected by g_cfgMtx
```

### Button Event Queue

```
taskInput (Core 1) → xQueueSend(g_btnQueue, &ev, 0)
                                     │
                                     ▼ (capacity: 16 events)
taskDisplay (Core 1) → xQueueReceive(g_btnQueue, &ev, 0)
```

Single-producer / single-consumer on the same core — no mutex needed for the queue itself; FreeRTOS queue is inherently thread-safe.

### Why mutexes over atomic reads for floats?

On Xtensa LX6, 32-bit loads/stores are atomic, but a `SensorData` struct is 24+ bytes — not atomically readable. A mutex guarantees the display task never reads a half-written sensor update.

---

## 13. OTA Update Pipeline

```
1. Build new firmware locally:
   pio run → .pio/build/nanodeck/firmware.bin

2. Upload via web dashboard:
   Browser POST /api/ota (binary body)
   OR
   ArduinoOTA (UDP discovery on LAN):
   pio run -t upload --upload-protocol espota

3. On ESP32:
   Update.begin() → allocates OTA partition
   Update.write()  → streams chunks to inactive OTA slot
   Update.end()    → verifies SHA256
   ESP.restart()   → bootloader swaps to new partition
```

NanoDeck uses the default ESP32 2-OTA-partition scheme (each ~1.28 MB). The currently running firmware is always in one partition; OTA writes to the other, then swaps on reboot.

---

## 14. Power Budget

| Component | Typical Current | Notes |
|---|---|---|
| ESP32 (WiFi active) | ~160 mA | Peaks to 240 mA during TX |
| ESP32 (WiFi idle, CPU) | ~80 mA | Base during computation |
| TFT ST7735 (BL on) | ~20 mA | Backlight tied to 3.3 V |
| OLED SSD1306 | ~8 mA | Full display |
| BMP280 | ~2.7 µA | Normal mode |
| DHT11 | ~2.5 mA | During measurement |
| **Total (typical)** | **~115 mA** | From 3.3 V rail |
| **USB 5 V draw** | **~180 mA** | Via LDO (efficiency ~65%) |

A standard USB port (500 mA) provides >2.5× headroom. WiFi TX bursts may cause brief voltage dips on poor-quality cables — use a cable with ≥28 AWG power conductors if the TFT flickers during WiFi activity.
