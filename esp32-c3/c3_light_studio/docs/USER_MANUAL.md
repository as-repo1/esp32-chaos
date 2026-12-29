# Chaos Light — Complete User Manual

This manual explains every control surface in **Chaos Light**: the Web Studio dashboard, the Top Touch Sensor (`Pet Mochi`), the Push Button / Joystick, all 7 OLED pages, the Offline Bluetooth Remote, and external Smart Home / Music / Ambilight integrations.

---

## 1. Web Studio Overview

Open the Web Studio in any browser at **`http://chaos-light.local/`** or the IP shown on OLED Page 0 / Page 5 (`http://<device-ip>/`). You can also install it as a home-screen web app (PWA via `/manifest.json`).

### Top Bar & Live Strip Preview
- **Connection Dot & Meta Line:** Shows connected Wi-Fi SSID, active LED count, synced local clock (`HH:MM`), and live estimated current draw pill (`mA` — click to open Telemetry).
- **Live Sync Badge:** Appears automatically when UDP/DDP/WebSocket live streaming is active.
- **Gear Icon (`⚙`) & Power Button (`ON`/`OFF`):** Opens Hardware & Touch Setup or toggles all LEDs immediately.
- **Live Virtual Strip:** Real-time browser preview bar reflecting active scene colors, zones, or pixel paint.

### Keyboard Shortcuts (Desktop Browser)
- `Space` — Toggle Power `ON / OFF`
- `↑` / `↓` — Adjust Brightness
- `←` / `→` — Previous / Next Scene
- `1` – `6` — Recall Presets `1`–`6`

---

## 2. Web Studio Tabs

### Tab 1 — Light (`web_light.png` & `web_painter.png`)
![Light Control Tab](images/web_light.png)

- **Brightness (`2% – 100%`)** & **Warmth (`2000K – 6500K`)** color-temperature slider.
- **Color Palette:** 8 quick swatches + native HTML color picker, plus independent **Primary** and **Secondary** effect colors.
- **Pixel Painter & 3-Stop Gradient Drawer:**
  - Pick **Start**, **Mid**, and **End** colors and click **Apply 3-Stop Gradient** across the strip.
  - Switch to manual **Brush** or **Eraser** and tap individual LEDs in the grid. Click **Save** to persist your painted frame to NVS flash (`c3light/paint`), or **Clear** to reset.
- **Presets (6 Slots):**
  - Tap any slot (`Warm Cozy`, `Focus`, `Aurora`, `Sunset`, `Night`, `Party`) to apply immediately.
  - Tap **Save**, then click any preset slot to overwrite it with the current Scene/Colors/Brightness/Speed/Direction.
  - Tap **Auto Cycle** to rotate through saved presets automatically.

![Pixel Painter Drawer](images/web_painter.png)

---

### Tab 2 — Scenes (`web_scenes.png`)
![Scenes Tab](images/web_scenes.png)

Chaos Light includes **18 hardware-rendered animation scenes**, plus **Speed (`5% – 100%`)**, **Intensity / Spread (`5% – 100%`)**, **Reverse Direction**, and **Mirror Center** symmetry controls.

| ID | Firmware Effect (`SCENE_NAMES`) | Web Studio Label |
|---:|---|---|
| `0` | Solid | Solid |
| `1` | Rainbow | Rainbow |
| `2` | Aurora | Aurora |
| `3` | Meteor | Candle |
| `4` | Breathe | Breathing |
| `5` | Fire | Comet |
| `6` | Twinkle | Scanner |
| `7` | Ocean | Twinkle |
| `8` | Comet | Ocean |
| `9` | Confetti | Color Fade |
| `10` | Sunset | Sunset Glow |
| `11` | Scanner | Dual Chase |
| `12` | Candle | Lightning |
| `13` | Theater | Meteor |
| `14` | Cyber | Bouncing |
| `15` | Lightning | Confetti |
| `16` | Lava | Plasma |
| `17` | Matrix | Party Strobe |

---

### Tab 3 — Zones (`web_zones.png`)
![Zones Tab](images/web_zones.png)

Enable **3-Zone Split** to divide your strip evenly into **Left Zone**, **Center Zone**, and **Right Zone** (e.g. `1–19`, `20–39`, `40–59` on a 59-LED strip), each with an independent color picker and ON/OFF toggle.

---

### Tab 4 — OLED Studio (`web_oled.png`)
![OLED Studio Tab](images/web_oled.png)

Configure every detail of the **1.3" SH1106 128×64 OLED**:
- **Screen & Style:** Jump directly to `Card`, `Clock`, `Faces`, `Anims`, `Strip`, `QR`, or `Setup`, and select the active **Watchface (`0–6`)**, **Companion Face (`0–4`)**, or **Ambient Animation (`0–7`)**.
- **Pages in Rotation (`oMask`):** Toggle any of the 7 pages on/off so button holds or auto-cycle skip pages you don't use (at least 1 page remains enabled).
- **OLED Brightness (`10–255`):** Hardware SH1106 contrast control.
- **Reaction Mode:**
  - `Always On` — Keeps OLED awake continuously
  - `Panel Off With Lights` — Sleeps the OLED whenever LEDs turn OFF
  - `Auto-Dim Idle (30s)` — Drops contrast to dim level after 30s without input
  - `Blank Idle (60s)` — Turns OLED panel off after 60s without input (wakes on touch/button/API)
- **Auto-Cycle Pages:** Rotate through enabled pages every `10s`, `20s`, or `60s` (`Off` by default).
- **Screensaver (`0–3600s`):** Launches `Mochi Face`, `Active Face`, `Active Animation`, or `Cycle Animations` after inactivity.
- **Top Header & Dots**, **HUD Feedback Popups**, **Flip 180°**, and **Invert Colors**.

---

### Tab 5 — Sync & Automation (`web_sync.png`)
![Sync & Automation Tab](images/web_sync.png)

- **Live Sync (WebSocket `:81`):**
  - **Music Sync:** Choose `Spectrum`, `Center Pulse`, or `Beat Flash` driven by either the **Built-in Beat Synth** (works everywhere over HTTP) or live **Microphone** (browser requires HTTPS or `localhost`).
  - **Screen Ambilight:** Captures average screen edge colors via browser screen-sharing API and streams RGB frames at real-time speed.
- **Focus & Sleep Timer:** One-tap `15m`, `30m`, or `60m` countdown; shows remaining time `S MM:SS` in the OLED header and powers LEDs off when finished.
- **Pomodoro Focus (`25m / 5m`):** Steady focus glow for 25 minutes (`F MM:SS`), automatically shifting to pulsing cyan for 5-minute breaks (`B MM:SS`).
- **Sunrise Wake Alarm:** Gradual warm dawn ramp (`5–45 mins`) ending at your wake time (`24h` format, NTP synced).
- **Daily Auto On / Off:** Schedules evening turn-on and bedtime turn-off automatically once NTP clock is synced.

---

### Setup Modal (`⚙` Icon — `web_setup.png`)
![Setup Modal](images/web_setup.png)

- **Live Telemetry & Shortcuts (expandable):** Shows live `Wi-Fi Signal (dBm)`, `Est. Power (mA / W)`, `Battery % & Voltage (GPIO 0)`, `Uptime`, and `Free Heap Memory`.
- **LED Strip Config:** `LED Count (1–300)`, `Data Pin (GPIO)`, `Color Order (RGB/GRB/BRG/GBR/RBG/BGR)`, and `Power Limit (800 / 1200 / 2000 mA / Unlimited)`.
- **Physical Control:** Switch between `HW-504 Joystick (X0 Y1)`, `Single Push Button` (`GPIO 5`), or `Disabled`.
- **Top Touch Sensor (Pet Mochi):** Enable/disable touch sensor, assign GPIO pin (default `6`), and map `Tap (1x)`, `Double Tap (2x)`, and `Hold / Stroke` actions.
- **BLE Proximity Auto-Wake:** Scans nearby BLE beacons every few seconds; turns lights ON automatically when your target phone/watch name or MAC (`proxTarget`, or blank = any strong BLE device) is stronger than `Signal Threshold (dBm)`, and turns lights OFF after `Away Timeout (Mins)` when out of range.
- **Timezone (`UTC Offset Hr`)**, **Custom Wi-Fi SSID / Password**, **Test LEDs** (chasing pixel diagnostic), **Reboot**, and **Save**.

---

## 3. Physical Controls & Petting Mochi

### A. Top Capacitive Touch Sensor (`TTP223` on `GPIO 6`)

The top touch pad gives your Chaos Light an interactive pet behavior plus customizable shortcuts (`Settings -> Top Touch Sensor` or OLED Setup Item `13`):

![Mochi Petting Reaction](images/oled_mochi_pet.png)

| Gesture | Default Action | What Happens | Configurable Options |
|---|---|---|---|
| **Hold / Stroke (`>= 450 ms`)** | **Pet & Purr Mochi** (`tl = 0`) | Hides the top status bar for a clean full-screen reaction where Mochi smoothly bounces with squishy crescent happy eyes (`◠  ◠`), blushing cheeks, a rounded U-smile (`◡`), rising pixel hearts, twinkling stars, and a sleek 16-pill bottom purr wave, settling back within `0.8s` (`<= 1s`) after you let go. If you are on another OLED page (like Clock), Mochi pops up temporarily (`oledPetPopup`) and returns afterward. | `Pet & Purr Mochi`, `Smooth Dimmer` (ramps `2–100%` & reverses each hold), `Sleep Timer 30m`, `Next OLED Page` |
| **Single Tap (`1x`)** | **Smart (Pet / Power)** (`t1 = 1`) | When viewing **Companion Faces (`Page 2`)** or an active **Screensaver**, a single tap pets Mochi (`~0.95s`) without turning your lights off. On any other page, a single tap toggles LED Power `ON / OFF`. | `Pet Mochi Only`, `Smart (Pet / Power)`, `Power ON/OFF + Pet`, `Next Scene + Pet`, `Next OLED Page` |
| **Double Tap (`2x`)** | **Next Scene** (`t2 = 1`) | Cycles through the 18 LED scenes (`0–17`) with an OLED toast. | `Off`, `Next Scene`, `Power ON/OFF`, `Next OLED Page`, `Next Preset` |

> **On-Device Quick Toggle:** On OLED **Page 6 (`Setup`)**, scroll to item **13 (`Touch`)** and single-click to cycle `Off` -> `Pet` -> `Smart` -> `Power` -> `Scene`.

---

### B. Single Push Button (`GPIO 5`)

If `Physical Control` is set to **Single Push Button** (active LOW to `GND`):

| Action | Normal Pages (`0–5`) | On-Device Settings Page (`6`) |
|---|---|---|
| **Single Click (`1x`)** | Toggle LEDs `ON / OFF` | Edit / Cycle currently highlighted setting |
| **Double Click (`2x`)** | Next Watchface / Face / Animation (Pages `1–3`), or Next LED Scene (Pages `0, 4, 5`) | Move down to next setting item (`1–13`) |
| **Triple Click (`3x`)** | Step Brightness (`25% -> 50% -> 75% -> 100% -> 25%`) | Step Brightness |
| **4+ Clicks** | Cycle through Presets `#1 – #6` | Cycle Presets |
| **Hold (`>= 500 ms`)** | Step to the next enabled OLED Page (repeats every `650 ms` while held) | Exit / step to next OLED Page |

---

### C. Optional HW-504 Analog Joystick (`X=GPIO 0, Y=GPIO 1, SW=GPIO 5`)

When **HW-504 Joystick** mode is enabled and detected at boot (`joyConnected = true`):
- **Push Switch (`SW`):** Same `1x / 2x / 3x / 4x / Hold` shortcuts as the Single Push Button.
- **Left / Right (`X`):** Step backward / forward through enabled OLED pages (and playfully steers Mochi's pupils!).
- **Up / Down (`Y`):**
  - On Pages `1–3`: Cycle Watchface / Companion Face / Animation style.
  - On Page `6` (`Setup`): Scroll up / down through the 13 settings.
  - On Pages `0, 4, 5`: Smoothly increase / decrease LED brightness.

---

## 4. OLED Display Pages & Status Bar (`128×64`)

### Top Status Bar (Pages `0–4, 6`)
From left to right:
1. **5-Bar Wi-Fi Signal Strength** (shows small offline circle when disconnected)
2. **Synced Local Time with Seconds (`HH:MM:SS`)**, or active **Focus (`F MM:SS`) / Break (`B MM:SS`) / Sleep (`S MM:SS`)** countdown
3. **Battery Icon & Percentage (`84%`)** when the `1:1` divider is present on `GPIO 0` (displays `--%` when USB-only with no divider)
4. **7 Page Indicator Dots** showing which page (`0–6`) is active

### Page Gallery

| Page | Title | Screenshot | Description |
|---:|---|---|---|
| `0` | **Light Card** | ![Page 0](images/oled_page0_card.png) | Active mode/scene name, `ON`/`OFF` pill, brightness bar + `%`, active Sleep/Pomodoro timer or IP address. |
| `1` | **Watchfaces (7)** | ![Page 1](images/oled_watchfaces_grid.png) | `0: Digital Bold` (with seconds box & progress bar), `1: Analog Dial`, `2: Split-Flap Cards`, `3: Pure Minimal`, `4: Classy Dress`, `5: Cyber Telemetry HUD`, `6: Big Stack Digital`. |
| `2` | **Companion Faces (5)** | ![Page 2](images/oled_faces_grid.png) | `0: Kawaii Mochi` (blinks, looks around, sleeps `zZ` when lights OFF, purrs with hearts when petted), `1: Cyber Visor`, `2: Wink & Hearts`, `3: Retro Focus Bot`, `4: Cozy Kitty`. |
| `3` | **Ambient Anims (8)** | ![Page 3](images/oled_anims_grid.png) | `0: 3D Starfield Warp`, `1: Matrix Rain`, `2: Ocean Waves & Fireflies`, `3: 3D Orbit Cube`, `4: Stickman Hurdles`, `5: Retro Pong Rally`, `6: Fireworks Burst`, `7: 3D DNA Helix`. |
| `4` | **Strip Spectrum** | ![Page 4](images/oled_page4_spectrum.png) | 24-bar real-time visualizer sampling actual LED strip colors + `#HEX`, Speed/Intensity, Brightness %. |
| `5` | **Quick-Connect QR** | ![Page 5](images/oled_page5_qr.png) | Scannable QR linking straight to `http://<IP>/` (or SoftAP Wi-Fi join QR when offline) + BLE status. |
| `6` | **Setup Menu** | ![Page 6](images/oled_page6_setup.png) | 13 scrollable settings: `OLED Bri`, `LED Bri`, `LED Pwr`, `React`, `AutoCyc`, `Saver`, `SvrType`, `Invert`, `Flip180`, `Header`, `Toasts`, `Input`, `Touch`. |

---

## 5. Offline Bluetooth Remote (`ble_remote.html`)

![BLE Offline Remote](images/web_ble_remote.png)

Open [`../../ble_remote.html`](../../ble_remote.html) in Chrome, Edge, or Bluefy (iOS) and click **Connect** -> select **`Chaos Light`**.
- Works even with zero Wi-Fi/internet access.
- Syncs Power, Brightness, Primary Color, and all 18 Scenes bidirectionally via BLE GATT notifications.

---

## 6. External Sync & Smart Home Integration

Chaos Light automatically advertises `_wled._tcp` via mDNS (`chaos-light.local`) and implements WLED-compatible discovery and streaming:
- **Home Assistant:** Add via **WLED integration** using the device IP or `chaos-light.local`.
- **SignalRGB / LedFX / Hyperion:** Stream real-time pixel frames to **DDP (UDP port `4048`)** or **WLED UDP (`21324`, protocols `WARLS=1`, `DRGB=2`, `DNRGB=4`)**. OLED Page 0 and Web UI show **`Live Sync`** automatically while receiving packets (reverts to normal scene `2.5s` after stream stops).
