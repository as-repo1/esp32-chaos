# Chaos Light — WB3L & ESP32 Smart LED Controller

Standalone, Wi-Fi-controlled **WS2812B** LED strip firmware with a responsive **Phone / iPad / Laptop** web studio, **32 animated scenes**, **interactive 2D color spectrum**, **Screen Ambilight & Music Sync**, **LiPo battery voltage & runtime monitoring**, **customizable dual push buttons**, **WLED/DDP compatibility**, and **wireless OTA updates**.

![Chaos Light Laptop Web Studio](docs/images/ui-laptop-light.png)

> **Deep-Dive Docs:** [ARCHITECTURE.md](ARCHITECTURE.md) (BK7231T SPI LED driver, flash storage, memory design) • [BUG_AUDIT.md](BUG_AUDIT.md) (full audit & verified fixes)

---

## Table of Contents

- [Highlights](#highlights)
- [Web Studio Screenshots](#web-studio-screenshots)
- [Hardware Photos & Wiring](#hardware-photos--wiring)
- [LiPo Battery Safety & Calibration](#lipo-battery-safety--calibration)
- [Quick Install (Linux / macOS / Windows)](#quick-install-linux--macos--windows)
- [Web UI & Feature Guide](#web-ui--feature-guide)
- [Dual Push-Button Controls](#dual-push-button-controls)
- [WLED, Home Assistant & API](#wled-home-assistant--api)
- [Screen Ambilight on HTTP (Chrome / Brave / Firefox)](#screen-ambilight-on-http-chrome--brave--firefox)
- [Troubleshooting](#troubleshooting)
- [Project Structure](#project-structure)

---

## Highlights

- **Cross-Platform Web Studio (`25.5 KB` gzipped in flash):** No cloud, no app required — responsive across **Phone** (`< 768px`), **iPad / Tablet** (`>= 768px`), and **Laptop / Desktop** (`>= 1080px`).
- **5 Built-in Themes:** **Midnight**, **AMOLED**, **Sunset**, **Emerald**, and **Light** (switchable from the header `◐` icon or **Setup** modal, saved in browser `localStorage`).
- **Interactive 2D Color Spectrum:** Drag/tap Hue + Saturation for both **Primary** and **Secondary** colors, **`⇄ L→R` / `R→L` spectrum flip**, **`Strip: L→R` / `R→L`** direction toggle, **`Exact Match` vs `Gamma Rich`**, per-channel **R/G/B balance sliders (`50–100%`)**, and **1-tap `Test R→G→B Order`**.
- **32 Scenes & Effects + Favorites (`★`):** Speed, Intensity/Spread, Reverse, Mirror Center, 3-Zone Split, 3-Stop Gradient, Pixel Painter (`MAX_LEDS = 60`), and 6 persistent presets with Auto Cycle.
- **Monitor & Wall Split Mode + Screen Ambilight:** Select exact monitor LED range (`monS..monE`), **1-tap Full Strip**, cinema black-bar crop (`12%`), chroma weighting, edge extension, and independent wall glow.
- **Live LiPo Battery & Runtime Estimator:** Reads internal `ADC0` (`12-bit BK7231T`, `0–2.4 V` scale) or optional external **`P23` (`ADC3`)** divider, shows voltage, `%`, low-battery pulsing warning (`<= 20%`), total draw (`mA`), and **estimated working time (`~Xh Ym`)** based on configurable `mAh` capacity.
- **System Specs & Resource Usage:** Real-time **RAM** (free & min heap), **Flash App Slot**, **Power Budget**, **Wi-Fi Signal**, **MCU / Clock**, **Loop Hz**, **SPI Frame Render `µs`**, **IP**, **MAC**, and **Uptime**.
- **Hardware-Timed WS2812B-V5 Driver (WB3L):** `3.25 MHz` 4-bit SPI (`0 → 308/923 ns`, `1 → 615/615 ns`, RXFIFO drained, `8` lead/trail LOW bytes, `400 µs` latch) — rock-solid colors and clean OFF/ON.
- **Wireless OTA Firmware Updates:** Upload `.uf2` directly from **Setup → Wireless Firmware Update (OTA)** (or via `install.sh` / `install.ps1` / `curl`) with no USB cable needed.
- **96-Key Flash Persistence:** Single 4 KB userdata sector with CRC32 integrity checks (`lib/Preferences/Preferences.cpp`).

---

## Web Studio Screenshots

### 32 Scenes Grid (Laptop — 4 Columns)
![32 Scenes Grid on Laptop](docs/images/ui-laptop-scenes.png)

### Sunset Theme (Laptop)
![Sunset Theme on Laptop](docs/images/ui-laptop-sunset.png)

### Responsive iPad & Phone Views
| iPad Portrait (`820px`) | Phone Light (`390px`) | Phone Scenes (`390px`) |
| :---: | :---: | :---: |
| ![iPad Light View](docs/images/ui-ipad-light.png) | ![Phone Light View](docs/images/ui-phone-light.png) | ![Phone Scenes View](docs/images/ui-phone-scenes.png) |

### Setup, Themes, LiPo Battery Monitor & Live Resource Specs
![Setup Modal with Themes, Battery Monitor, and System Specs](docs/images/ui-setup-specs.png)

---

## Hardware Photos & Wiring

### WB3L Module Reference & Real Build Photos

| WB3L Silkscreen Pads (Back) | Wired WB3L Build | ESP32-WROOM Dual-Button Setup |
| :---: | :---: | :---: |
| ![WB3L Back Pinout](docs/images/hw-wb3l-pinout.jpg) | ![WB3L Soldered Wires](docs/images/hw-wb3l-soldered.jpg) | ![ESP32-WROOM Breadboard](docs/images/hw-esp32-breadboard.jpg) |

| TP4056 USB-C LiPo Charger | Mounted WS2812B LED Strip |
| :---: | :---: |
| ![TP4056 USB-C LiPo Charger](docs/images/hw-tp4056.jpg) | ![WS2812B LED Strip](docs/images/hw-led-strip.jpg) |

### WB3L (`BK7231T`) Pinout Mapping

| Connection | Web UI Setting | Printed Pad on WB3L | Arduino / GPIO | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **WS2812B `DIN`** | Data Pin = `16` *(fixed)* | **`P16`** | `16` (`D7`, MOSI) | Left side between `PWM2` and `TXD2`. **Do NOT use bottom `SI` pad!** |
| **Left Button** *(→ `G`)* | Left Button = `8` | **`PWM2`** | `8` (`D8`, `P8`) | Active LOW (`INPUT_PULLUP`) |
| **Right Button** *(→ `G`)* | Right Button = `9` | **`PWM3`** | `9` (`D5`, `P9`) | Active LOW (`INPUT_PULLUP`) |
| **Battery Divider** *(opt.)* | `External P23 Divider` | **`ADC`** | `23` (`A0`, `P23`) | `100kΩ + 100kΩ` divider from `B+` |
| **Reset / Flash** *(→ `G`)* | — | **`CEN`** | — | Tap once to reset or enter UART flash mode |
| **UART Flasher** *(initial only)* | — | **`RXD1` / `TXD1`** | `10` / `11` | Only needed for first USB-UART flash; unnecessary for OTA |
| **Power (`+3.3 V`)** | — | **`33`** | — | **3.0–3.6 V max** — see battery warning below |
| **Ground (`GND`)** | — | **`G`** | — | **Must share common GND** with LED strip PSU |

```text
                 [ Antenna at Top ]
               +--------------------+
            NC | 1               16 | TXD1 (P11) -> Flasher RX (initial flash only)
   ADC (P23)   | 2               15 | RXD1 (P10) <- Flasher TX (initial flash only)
   Reset -> CEN| 3               14 | PWM1 (P7)
           P14 | 4     WB3L      13 | PWM2 (P8)  <- Left Button (to G)
          PWM5 | 5               12 | P16        -> WS2812B DIN (fixed SPI MOSI)
          PWM4 | 6               11 | TXD2 (P0)
          PWM0 | 7               10 | PWM3 (P9)  <- Right Button (to G)
   3.3V ->  33 | 8                9 | G          -- Common GND (with 5V LED PSU)
               +--------------------+
```

### ESP32-WROOM Variant Notes (`c3_light_studio`)
- **LED Strip `DIN`:** `D18` (`GPIO 18`, IDF-native RMT)
- **Left Button:** `D4` (`GPIO 4` → `GND`)
- **Right Button:** `D23` (`GPIO 23` → `GND`)

---

## LiPo Battery Safety & Calibration

> [!CAUTION]
> **WB3L max supply voltage is `3.6 V`.** A fully charged 1S LiPo (`4.2 V`) connected directly to pad **`33`** exceeds the datasheet rating and can permanently damage the chip.
> - Use a **`3.3 V` LDO regulator** (such as `HT7333` or `ME6211`, or a `TP4056` + `3.3 V` LDO).
> - Behind a `3.3 V` LDO, internal `ADC0` stays flat near `3.3 V` until near empty. For accurate **`4.2 V → 3.3 V`** tracking, wire a **`100kΩ + 100kΩ`** resistor divider from `B+` to **`ADC` (`P23` / `ADC3`)** and choose **`External P23 Divider (ADC3)`** in Settings.

### Calibrating Voltage & Runtime
1. Measure your battery voltage with a multimeter.
2. Open **Setup → LiPo Battery Monitor** and set:
   - **Scale Multiplier** = `current_scale × (multimeter_V / displayed_V)` *(default `2.00`)*
   - **Battery Capacity (mAh)** = the `mAh` printed on your LiPo cell *(e.g. `1000`, `2000`, `4920`)*
3. Click **Save**. Runtime updates dynamically based on brightness, power draw, and `75 mA` estimated Wi-Fi MCU draw (with a `10%` reserve margin).

---

## Quick Install (Linux / macOS / Windows)

Both one-click installers handle **PlatformIO** checks, pack `web_ui.html` → `include/web_ui_gz.h`, build **WB3L** or **ESP32**, and flash via **Wi-Fi OTA**, **USB Serial**, or **Build Only**.

### Linux / macOS
```bash
chmod +x install.sh
./install.sh
```

### Windows
- **Double-click** `install.bat`, **or** run in PowerShell:
  ```powershell
  .\install.ps1
  ```

### Manual Build & Flash Commands

| Task | Command |
| :--- | :--- |
| **Build WB3L** | `pio run -d .` |
| **Wireless OTA (WB3L)** | `curl --noproxy '*' -F "update=@.pio/build/wb3l/firmware.uf2" http://192.168.1.3/update` |
| **USB Serial (WB3L)** | `ltchiptool flash write -d /dev/ttyACM0 -B 115200 -b 115200 .pio/build/wb3l/firmware.uf2` |
| **Rebuild Web UI header** | Handled automatically by `install.sh` / `install.ps1` (Python `gzip` → `include/web_ui_gz.h`) |

Current WB3L build footprint (`LibreTiny 1.14.0`):
- **RAM:** `122,832 B` / `262,144 B` (`46.9%`)
- **Flash:** `631,288 B` / `1,083,136 B` (`58.3%`)
- **Output UF2:** `.pio/build/wb3l/firmware.uf2`

### First Boot & Wi-Fi
- Connects to saved custom Wi-Fi or defaults in [include/config.h](include/config.h) (`12 s` boot wait, retries every `15 s`).
- If unreachable, opens fallback hotspot **`Chaos-Light`** (password **`12345678`**) at **`http://192.168.4.1/`**.
- Advertises **`http://chaos-light.local/`** via mDNS (`_http._tcp` and `_wled._tcp`).

---

## Web UI & Feature Guide

- **Light Tab:** Brightness (with live `~Xh Ym left`), Color Richness, Warmth (`2000–6500 K`), **2D Color Spectrum** (`Edit Primary` / `Edit Secondary`, `⇄ L→R` flip), quick swatches, `Swap Colors`, `Strip: L→R`, **`Exact Match` / `Gamma Rich`**, **Color Calibration & Order Test** (`R/G/B` balance + `Test R→G→B Order`), **Pixel Painter & 3-Stop Gradient**, and **6 Presets** (`Auto Cycle` / `Save`).
- **Scenes Tab:** All **32 effects** with `All` / `★ Favorites` filter, per-scene star toggle, Speed, Intensity/Spread, Reverse, and Mirror Center.
- **Zones Tab:** Independent **Left / Center / Right** 3-zone color and power control.
- **Sync Tab:** Music Sync (Beat Synth / Microphone) & Screen Ambilight, **Monitor & Wall Split Mode** (`monS..monE`, **Use Full Strip**, `1/2/3` zones, `Extend Screen Colors` / `Solid Wall Color` / `Off`, cinema black-bar crop, smoothing, boost), **Test Edge Notify Pulse**, Sleep Timer (`15/30/60m`), Pomodoro (`25m/5m`), Sunrise Wake Alarm, and Daily Auto On/Off.
- **Setup Modal (`⚙`):** **Appearance Theme** (`5` themes), **LiPo Battery Monitor**, **System Specs & Resource Usage**, LED/Power config, **Dual Button Actions**, Timezone & Wi-Fi, **Wireless Firmware Update (OTA)**, `Test LEDs`, and `Reboot`.
- **Keyboard Shortcuts (Laptop):** `Space` = Power • `↑`/`↓` = Brightness • `←`/`→` = Scenes • `1`–`6` = Presets.

---

## Dual Push-Button Controls

Default mapping (`Left = P8 / PWM2`, `Right = P9 / PWM3`, both active LOW to `G`):

| Gesture | Left Button (`PWM2 / P8`) | Right Button (`PWM3 / P9`) | Both Together (`L+R`) |
| :--- | :--- | :--- | :--- |
| **1x Tap** | Power ON / OFF | Next LED Scene | Sleep Timer 30m (toggle) |
| **2x Tap** | Prev LED Scene | Next Preset (`#1–#6`) | — |
| **Hold (`0.45 s+`)** | Smooth Dim Down | Smooth Brighten Up | — |
| **3x Tap** | Cycle Brightness (`25/50/75/100%`) | Cycle Brightness (`25/50/75/100%`) | — |
| **4x Tap** | Next Preset | Next Preset | — |

All 7 slots (`Left 1x/2x/Hold`, `Right 1x/2x/Hold`, `L+R Combo`) are remappable from **Setup → Dual Button Actions** to **18 actions**:
`Off / None`, `Power ON / OFF`, `Next LED Scene`, `Prev LED Scene`, `Next Preset`, `Prev Preset`, `Dim Down`, `Brighten Up`, `Speed Up`, `Speed Down`, `Toggle Playlist`, `Toggle Mirror`, `Toggle Reverse`, `Sleep Timer 30m`, `Pomodoro Focus (25m)`, `Warm White Solid`, `Next Favorite Scene`, `Toggle Split Mode`.

---

## WLED, Home Assistant & API

| Setting | Value |
| :--- | :--- |
| **Auto-discovery name** | `Chaos Light` (`_wled._tcp` on port `80`) |
| **IP / Hostname** | `192.168.1.3` / `chaos-light.local` |
| **WLED UDP Port** | **`21324`** *(WLED app, LedFX, Hyperion)* |
| **DDP UDP Port** | **`4048`** *(SignalRGB, Hyperion, xLights)* |
| **WebSocket Port** | **`81`** (`0xAA` live stream, `0xAB` pixel paint, WLED JSON text) |

In the **WLED Mobile App**, tap **`+` → Discover Lights** — or add **`192.168.1.3`** manually if mDNS discovery is blocked on your router.

### Key HTTP Endpoints
- `GET /api/status` — Full state, battery voltage/runtime, specs, RAM/Flash, loop rate
- `GET /api/set?on=1&bri=50&fx=1&r=255&g=120&b=40&gam=0` — Control lights
- `GET /api/notify?r=56&g=225&b=130&ms=800` — Non-destructive edge pulse (`all=1` for full strip)
- `GET /api/cfg?monS=1&monE=59&batCap=4920&order=GRB` — Persistent config update
- `GET /api/test?mode=rgb` — Flash pure **Red → Green → Blue** to verify color order
- `GET /api/stream/stop` / `GET /api/stream/resume` — Pause or resume UDP/WS sync
- `POST /update` / `POST /api/update` — Multipart `.uf2` OTA firmware upload
- `GET/POST /json/state`, `GET /json/info`, `GET /json/eff`, `GET /json` — WLED JSON API

---

## Screen Ambilight on HTTP (Chrome / Brave / Firefox)

Browsers block `getDisplayMedia()` (screen capture) on plain `http://192.168.1.3/`.

- **Chrome / Brave / Edge:** Open `brave://flags/#unsafely-treat-insecure-origin-as-secure` (or `chrome://flags/...`), add `http://192.168.1.3`, set **Enabled**, and **Relaunch**.
- **Firefox:** Firefox blocks `getDisplayMedia()` on HTTP LAN IPs even with `about:config` flags. Forward both ports to `localhost` (which Firefox treats as secure):
  ```bash
  socat TCP-LISTEN:8080,fork,reuseaddr TCP:192.168.1.3:80 &
  socat TCP-LISTEN:81,fork,reuseaddr TCP:192.168.1.3:81 &
  ```
  Then open **`http://localhost:8080/`** in Firefox → **Sync → Screen Ambilight → Start**. *(Stop later with `pkill socat`.)*

---

## Troubleshooting

- **Colors don't match what I pick:** Run **Color Calibration & Order Test → Test R→G→B Order**. Most WS2812B strips are **`GRB`** (not `RBG`/`RGB`). Also toggle **`Gamma Rich` → `Exact Match`** so hex colors aren't shifted by gamma.
- **Only part of the strip lights during Screen Ambilight:** Open **Sync → Monitor & Wall Split Mode** and tap **Use Full Strip (1 – 59)**, or choose **Extend Screen Colors** / **Solid Wall Color**.
- **OFF/ON fails or brightness shifts colors:** Check your **battery voltage** — below `3.5 V` under high current causes brownouts and color shifts toward red/yellow. Also confirm `DIN` is connected to **`P16`** (not `SI`) with a **shared `GND`**.
- **Settings lost after reboot:** Fixed in the latest build (`PREFS_MAX_ENTRIES` raised from `48` → `96` in [lib/Preferences/Preferences.cpp](lib/Preferences/Preferences.cpp)).
- **Browser shows old UI after OTA:** Hard-refresh (`Ctrl+Shift+R` / clear site cache).

---

## Project Structure

```text
wb3l_chaos_light/
├── src/
│   ├── main.cpp              # Web server, 32 scenes, battery ADC, buttons, OTA, WLED/UDP/WS
│   ├── BekenNeoPixel.cpp     # 3.25 MHz 4-bit BK7231T hardware SPI WS2812B-V5 driver
│   └── BekenNeoPixel.h
├── include/
│   ├── config.h              # Pin defaults, Wi-Fi defaults, scene/preset counts
│   ├── lt_compat.h           # LibreTiny compatibility macros
│   └── web_ui_gz.h           # Auto-generated gzipped Web Studio header
├── lib/Preferences/          # 96-key CRC32 flash storage in 4 KB userdata sector
├── docs/images/              # Real hardware photos & @2x live Web UI screenshots
├── web_ui.html               # Responsive Phone / iPad / Laptop source Web UI
├── install.sh                # One-click Linux / macOS installer (WB3L & ESP32)
├── install.ps1 / install.bat # One-click Windows installer (WB3L & ESP32)
├── ARCHITECTURE.md           # Technical architecture deep-dive
├── BUG_AUDIT.md              # Full code audit & verified fix log
└── platformio.ini            # LibreTiny WB3L build config
```
