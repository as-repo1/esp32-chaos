# 🎵 LumiOS — Smart Desk Operating System & Ambient Light Studio

<div align="center">

![ESP32-S3](https://img.shields.io/badge/SoC-ESP32--S3-E7352C?style=for-the-badge&logo=espressif&logoColor=white)
![Display](https://img.shields.io/badge/OLED-1.3%22%20SH1106%20128x64-007ACC?style=for-the-badge)
![Bluetooth](https://img.shields.io/badge/BLE%20HID-Media%20Dial%20%7C%20Mouse%20%7C%20Macros-6366F1?style=for-the-badge&logo=bluetooth&logoColor=white)
![WiFi](https://img.shields.io/badge/Wi--Fi-Dual%20Failover-10B981?style=for-the-badge&logo=wifi&logoColor=white)
![Sensors](https://img.shields.io/badge/Radar-HC--SR04%20%7C%20Air--Fader%20%7C%20Presence%20%7C%20Servo-10B981?style=for-the-badge)
![Audio](https://img.shields.io/badge/Speaker-Sound%20FX%20Engine-F59E0B?style=for-the-badge)
![LEDs](https://img.shields.io/badge/LEDs-WS2812B%2059--LED-F59E0B?style=for-the-badge)
![License](https://img.shields.io/badge/License-MIT-EC4899?style=for-the-badge)

<p align="center">
  <strong>Feature-Phone Style Desk Operating System powered by ESP32-S3.</strong><br>
  Features a horizontal carousel app launcher on a 1.3" OLED, multi-profile Bluetooth Low Energy (Media Dial, Wireless Mouse, Keyboard Hotkeys), non-blocking hardware Sound FX tone engine, Touchless Air-Fader dimmer & volume control, Smart Desk Presence Radar with auto-sleep/wake, Gesture Engine 2.0, SG90 autonomous radar sweeper, Now Playing HUD with 64×64 Album Art Cover, and flicker-free 59-LED WS2812B ambient lighting.
</p>

</div>

---

## 📌 Complete Hardware Pin Diagram & Wiring

> 📖 **Standalone Reference:** See [PIN-diagram.md](file:///home/chaos/coding/esp32/s3/PIN-diagram.md) for the dedicated wiring schematic and electrical characteristics.

### 1. ASCII Circuit & Wiring Schematic

```
                            +-----------------------------+
                            |     5V DC Power Source      |
                            +--------------+--------------+
                                           |
                                    +5V / VIN (Red)
                +--------------------------+--------------------------+
                |                                                     |
            +---+---+                                             +---+---+
            |  5V   |                                             |  GND  |
            |       |                                             |       |
            |       |   [ESP32-S3-DevKitC-1 N16R8 Dual USB-C]     |       |
            |       |                                             +---+---+
            | GPIO1 +----------------+                                | Common GND
            |       |                | 800kHz WS2812B Data (10mA)     | (Black)
            | GPIO2 +----------+     |                                |
            |       |          |     | HC-SR04 TRIG (10µs pulse)      |
            | GPIO3 +-----+    |     | HC-SR04 ECHO (Echo signal)     |
            |       |     |    |     |                                |
            | GPIO4 +--+  |    |     | NAV LEFT Button (Active LOW)   |
            | GPIO5 +--|--+    |     | NAV RIGHT Button (Active LOW)  |
            | GPIO7 +--|--|----+     | NAV SELECT Button (Active LOW) |
            | GPIO9 +--|--|----+     | Dedicated BLE Mode Button      |
            |       |  |  |    |     |                                |
            | GPIO6 +--|--|----+     | OLED SCL (400kHz Fast I2C)     |
            | GPIO8 +--|--|----+     | OLED SDA (400kHz Fast I2C)     |
            |       |  |  |    |     |                                |
            | GPIO10+--|--|----+     | Free Expansion GPIO 10 (ADC1)  |
            | GPIO12+--|--|----+     | SG90 Micro Servo PWM (50Hz)    |
            | GPIO13+--|--|----+     | Capacitive Touch TTP223 (Back) |
            | GPIO14+--|--|----+     | Piezo Speaker Sound FX (LEDC)  |
            |  3V3  +--|--|----+     | 3.3V Logic Rail                |
            +---+---+  |  |    |     |                                |
                |      |  |    |     |                                |
       3.3V Rail+------+  |    |     |                                |
                          |    |     |                                |
    +---------------------+----+     |                                |
    | OLED SH1106 Display            |                                |
    | SDA: GPIO 8  |  SCL: GPIO 6    |                                |
    | VCC: 3.3V    |  GND: GND ------+                                |
    +--------------------------------+                                |
                                                                      |
    +-----------------------------------------------------------------+
    | WS2812B LED Strip (59 LEDs)                                     |
    | DIN: GPIO 1  |  5V: 5V Rail  |  GND: Common GND                 |
    +-----------------------------------------------------------------+
```

---

### 2. GPIO Pin Allocation Table

| Peripheral | Board Pin Label | ESP32-S3 GPIO | Wire Color | Signal / Electrical Characteristics |
| :--- | :--- | :--- | :--- | :--- |
| **WS2812B LED Data** | `IO1` | **GPIO 1** | Green | 800 kHz NRZ (`GPIO_DRIVE_CAP_1`, 10mA slew rate — flicker-free) |
| **WS2812B Power** | `5V` / `VIN` | `5V` Rail | Red | 5.0V DC high-current rail |
| **WS2812B Ground** | `GND` | `GND` | White/Black | Common Ground with ESP32 |
| **Nav Button LEFT** | `IO4` | **GPIO 4** | Yellow | Previous Card / Action 1 (`INPUT_PULLUP`, Active LOW) |
| **Nav Button RIGHT** | `IO5` | **GPIO 5** | Green | Next Card / Action 2 (`INPUT_PULLUP`, Active LOW) |
| **Nav Button SELECT** | `IO7` | **GPIO 7** | Purple | Select / Open App / Confirm (`INPUT_PULLUP`, Active LOW) |
| **BLE Mode Button** | `IO9` | **GPIO 9** | Blue | Cycle BLE Profile (Media / Mouse / Keys) (`INPUT_PULLUP`) |
| **Capacitive Touch** | `IO13` | **GPIO 13** | Orange | TTP223 Touch Button (Context Back / Carousel Exit) |
| **Speaker Audio** | `IO14` | **GPIO 14** | Red / White | LEDC PWM Non-Blocking Sound FX Engine (Ticks, Chirps, Jingle) |
| **Onboard RGB LED**| Internal NeoPixel| **GPIO 48**| Internal | Multi-State Status Monitor, Audio Beat VU Pulse & Game FX Beacon |
| **OLED Display SCL** | `IO6` | **GPIO 6** | Yellow | Hardware I2C Clock (400 kHz Fast Mode) |
| **OLED Display SDA** | `IO8` | **GPIO 8** | Blue | Hardware I2C Data (400 kHz Fast Mode) |
| **OLED VCC & GND** | `3V3` & `GND`| `3.3V` & `GND`| Red & Black | 3.3V DC logic power & common ground |
| **HC-SR04 Sonar** | `IO2` (Trig) | **GPIO 2** | White | Ultrasonic 10µs TTL trigger pulse |
| **HC-SR04 Sonar** | `IO3` (Echo) | **GPIO 3** | Gray | Ultrasonic Echo return pulse (20ms timeout) |
| **Free Expansion** | `IO10` | **GPIO 10** | Free | Unallocated analog-safe GPIO (ADC1_CH9 — Wi-Fi safe) |
| **SG90 Servo PWM** | `IO12` | **GPIO 12** | Orange | 50Hz PWM angle signal (14-bit resolution, 0°–180°) |

---

## ⚡ LumiOS Operating System Features

### 1. 🎠 Horizontal Carousel App Launcher (Feature Phone Style)
The home screen is a smooth horizontal carousel featuring 3 visible cards (Left peek, Center magnified card with header badge and double border, Right peek), pagination dots, and a live top status bar:
* **Top Status Bar:** Real-time clock (`HH:MM`), Wi-Fi status (`WIFI`/`DISC`), BLE Mode badge (`[MED]`, `[MOU]`, `[KEY]`), Sound FX status (`SND`/`MUT`), Power indicator (`USB`), and ESP32 temperature (`°C`).
* **Navigating the OS:**
  * **3-Button Navigation (Standard):**
    * **LEFT / RIGHT:** Scroll through apps with responsive acoustic tick sounds.
    * **SELECT:** Open the focused application with a confirmation chirp.
    * **TOUCH SENSOR (GPIO 13):** Instantly exits back to the Carousel from any app, or acts as a quick Play/Pause toggle when on the home screen.
    * **LONG PRESS SELECT (> 650ms):** Emergency exit back to the Home Carousel.
  * **1-Button Navigation (Ultra-Minimalist / BOOT button only):**
    * **SHORT TAP (< 450ms):** Advance to Next App / Next Item / Next Effect.
    * **HOLD (> 450ms):** Open App / Toggle Active Setting / Play-Pause.
    * **LONG HOLD (> 1100ms) or TOUCH PAD (IO13):** Back / Exit to Parent Menu or Carousel.

### 2. 📱 Built-in Applications (7 System Apps)
1. **Now Playing (`APP_MUSIC`):** Dedicated music HUD with borderless, edge-to-edge 64×64 Album Art on the left (filling `x: 0..63, y: 0..63` flush to the bezel), live scrolling marquee track title, artist subtitle, progress bar with auto-advance, and dynamic audio visualizer. Supports online auto-fetch of official album artwork and real-time playback control from Web Studio.
2. **Desk Lights (`APP_LIGHTS`):** Real-time LED strip controller to cycle 10 visual effects (Rainbow, Plasma, Matrix, Comet, Fire, Cyber Pulse), adjust brightness, and toggle light power.
3. **Bluetooth HID (`APP_BLUETOOTH`):** Multi-profile wireless controller with dynamic on-screen button mapping. Features asynchronous 50ms hold-and-release report queue ensuring consumer control media keys (Vol+, Vol-, Play/Pause, Next, Prev) register reliably across Windows, Android, macOS, and Linux!
4. **Retro Clock (`APP_CLOCK`):** 8 selectable watch faces (Studio Minimal, Chronos Duo, Bauhaus Typo, Cyber Orbit HUD, Neo Horizon, Aviator Pilot, Neo-Tokyo, and **Zen Minimal**) saved to NVS memory.
5. **Radar & Actuator Hub (`APP_SENSORS`):** Live circular polar radar HUD with rotating sweep beam, real-time distance in cm, target detection blips, Touchless Air-Fader status, and SG90 radar angle.
6. **Settings & OS Categories (`APP_SETTINGS`):** 5-folder hierarchical settings suite for hardware toggles, service modules, display contrast, radar parameters, and system diagnostics.
7. **Retro Arcade Mini Games (`APP_GAMES`):** Built-in retro arcade suite with 4 mini games on the 128x64 OLED:
   * 🐍 **Retro Snake:** Classic turn-and-eat gameplay with apples, speed boost on Select, and NVS high score storage.
   * 🏓 **Brick Breaker / Pong:** Smooth paddle sliding, 3 rows of destructible bricks, angle deflection physics, and sound chimes.
   * 👾 **Space Invaders:** Marching alien fleet dropping bombs, defense laser cannon, and score waves.
   * 🐤 **Flappy Pixel:** One-button flap control, scrolling pipe obstacles, and instant point feedback.
   * **Controls:** 4 hardware buttons (Left, Right, Select/Action, BLE/Boost) + Capacitive Touch (Context Exit / Back to Menu), plus interactive Web Virtual Gamepad!

### 3. 💡 ESP32-S3 Onboard Internal RGB LED Engine
Built-in intelligent multi-state lighting engine utilizing the ESP32-S3 onboard NeoPixel on GPIO 48:
* **Smart Status Monitor:**
  * **Cyan Breathing Pulse:** Booting / connecting to Wi-Fi & BLE.
  * **Solid Emerald Heartbeat:** Online, healthy, and standby.
  * **Breathing Violet with Beat Pulse:** Active Now Playing media playback.
  * **Bright Red Strobe:** Radar proximity alert (obstacle detected &lt;10cm).
  * **Gold High-Score Flash:** New arcade high score reached!
* **Multiple Operating Modes:** Smart Status + Beat VU (Mode 0), Ambient Desk Mirror (Mode 1), Audio VU Beat Strobe Only (Mode 2), Game FX Only (Mode 3), and Off (Mode 4).
* **Web Studio Integration:** Dedicated card with live RGB color dot preview, brightness slider, and GPIO remapping.

### 3. 📌 Dynamic GPIO Pin Customization & Web Remapping
LumiOS v2 allows remapping every peripheral pin dynamically through the Web Studio:
* **NVS Pinout Persistence:** Pins are stored persistently in NVS namespace `lumios_pins`.
* **Hardware Self-Remap on Boot:** `PinConfig` loads at the beginning of `setup()` before any peripheral initializes.
* **Web Studio Pin Management Card:** Dedicated UI card with 4 categorized columns (Lighting & Display, Sensors & Actuators, Switches & Touch, Audio & Strapping).
* **Live Conflict Validation:** Automatically detects duplicate GPIO assignments.
* **REST API:**
  * Remap pins: `GET /set?pin_led=1&pin_trig=2&pin_echo=3&pin_btn_l=4&pin_btn_r=5&pin_btn_sel=7&pin_btn_ble=9&pin_touch=13&pin_servo=12&pin_snd=14&pin_sda=8&pin_scl=6`
  * Reset to factory defaults: `GET /set?pin_reset=1`
  * Inspect current pins: `GET /status` returns `"pins": { "led": 1, "trig": 2, "echo": 3, ... }`

### 4. 🎨 Minimalist & Elegant Visual Themes
LumiOS Web Studio includes 11 handcrafted themes, featuring 5 new minimal and elegant luxury aesthetics:
* **⚪ Zen Minimalist (`zen`):** Dieter Rams & Bauhaus monochrome purity. Deep matte carbon with crisp porcelain white and whisper-quiet micro-contrasts.
* **✨ Champagne Atelier (`champagne`):** Warm obsidian silk with satin champagne gold & warm ivory. Boutique atelier luxury.
* **🏛️ Titanium Minimal (`titanium`):** Apple Space Black & architectural slate. Precision cool-grey tones with hairline platinum accents.
* **🌿 Alpine Botanical (`sage`):** Organic eucalyptus sage & Japanese matcha slate. Serene, calming, and soothing to the eyes.
* **🌙 Velvet Midnight (`midnight`):** Bespoke Savile Row midnight navy with soft royal sapphire & pearl white accents.
* **1-Click Atmospheric Quick Scenes:** Added Zen Paper Lantern (2400K Washi), Nordic Hygge (2700K Golden Hearth), Kyoto Atelier (Matcha Jade), and Velvet Indigo.

### 5. 🔌 IoT Device Profiling & Dynamic Self-Optimization
LumiOS automatically adapts its runtime engine and pin states based on what physical hardware is marked as connected:
* **Dynamic Hardware Detaching:** When a peripheral is toggled OFF (via Web UI or OLED), its LEDC PWM channels, timer interrupts, and edge interrupts are dynamically deallocated, and the pins are placed into high-impedance `INPUT` mode.
  * **Sonar OFF:** Detaches echo edge interrupt, disables 10µs trigger pulses, clamps distance to `999.0cm`. Saves CPU wakeups.
  * **Servo OFF:** Detaches 50Hz LEDC timer and deallocates hardware PWM channel.
  * **LEDs OFF:** Deallocates NeoPixel timing engine and clears frame buffers.
* **Energy & CPU Savings:** Disabling unused peripherals reduces idle power consumption by ~80-100mA and eliminates spurious interrupt wakeups.
* **NVS Hardware Persistence:** Profiles are stored persistently in NVS namespace `lumios_hw`.
* **REST API Control:**
  * Toggle peripherals: `/set?hw_led=1&hw_sonar=1&hw_servo=1&hw_snd=1&hw_nav_btns=3&hw_touch=1`
  * Inspect hardware state: `GET /status` returns `"hw": { "led": true, "sonar": true, "servo": true, ... }`

### 6. 🦇 Ultrasonic Flagship Multi-Role Radar (HC-SR04)
* **Touchless Air-Fader (Dimmer & Volume):** Hover hand 5cm–35cm above the sensor to smoothly fade LED brightness (5%–100%) or adjust host media volume via BLE HID.
* **Smart Desk Presence Radar & Eco-Sleep:** Detects user presence (<65cm radius). Automatically restores OLED contrast and wakes LEDs upon sitting down; dims OLED to 20 after 60s idle to prevent burn-in.
* **Gesture Engine 2.0:** Wave (<550ms, 3–18cm) = Next Track; Double Wave (<750ms) = Previous Track; Hover (>700ms) = Play/Pause.

### 7. 🤖 SG90 Micro Servo Actuator
Configurable via the Sensor App or Web API into 4 operational modes:
* **Mode 0 (Volume / Progress Meter):** The servo arm moves from 0° to 180° tracking playback progress or brightness.
* **Mode 1 (Autonomous Radar Sweeper):** Sweeps smoothly $15^\circ \leftrightarrow 165^\circ$ as a desktop radar scanner.
* **Mode 2 (Target Proximity Tracker):** Interactively tracks hand / target distance in real time.
* **Mode 3 (Manual Angle):** Adjust angle directly via slider or buttons. Anti-jitter driver relaxes H-bridge after 350ms.

### 7. 🔊 Hardware Sound FX Tone Engine (GPIO 14)
Non-blocking LEDC PWM tone generator providing crisp acoustic feedback:
* **Navigation Ticks:** 1800Hz / 12ms soft clicks while scrolling.
* **Select Chirp:** 2200Hz / 40ms confirmation chime.
* **Back Buzz:** 600Hz / 50ms exit tone.
* **Mode Switch:** Dual-frequency melodic chime (1200Hz → 2400Hz).
* **Proximity Alert:** Warning alert tone when obstacle detected within critical zone (<10cm).
* **Startup Jingle:** 3-note ascending startup chime (C5 → E5 → G5).

### 8. 📱 QR Portal & Mobile-Optimized Web Studio
* **On-Demand OLED Hardware QR Generator (`OLED_MODE_QR_WEB` / Mode 5):**
  * Generates a 58×58 2x scaled Version 3 QR code directly on the desk 1.3" OLED display in real time using the device's actual network IP.
  * Point your smartphone camera at the desk OLED from 15–30cm away to open the full touchscreen studio in 1 second.
  * **How to trigger from physical buttons:** Open `APP_SETTINGS` → `📁 [5] SYSTEM DIAGNOSTICS` → Select `► [ SHOW WEB QR CODE ]`.
  * **How to trigger from Web Studio:** Click **"📺 Show Web QR on OLED"** on any connected PC/laptop.
  * **Instant Exit:** Tapping any physical button or the capacitive touch pad immediately exits back to the OS.
* **Top Header "📱 Scan QR" Button & Connect Modal:**
  * Permanent header shortcut in the Web Studio opens a high-contrast QR connect modal for guests or instant phone pairing.
  * Includes one-click **"Copy Portal Link"** and instant **"Show on OLED"** buttons.
* **Full Mobile Touchscreen Optimization:**
  * **Fixed Glass Bottom Navigation Bar:** Floating dock with blur backdrop (`backdrop-filter: blur(28px)`), safe-area insets (`env(safe-area-inset-bottom)`), and active indicator badge.
  * **Touch-Friendly Controls:** 44px+ touch targets, enlarged 26px slider thumbs for fingers (`@media (pointer: coarse)`), and `touch-action: none` on the color wheel canvas.
  * **Adaptive Viewport Height:** Full `100dvh` layout prevents awkward URL-bar jumping on iOS Safari and Chrome Android.
  * **Responsive Single-Column Cards:** Sliders, color pickers, and IoT device configuration tiles stack vertically on phones with zero horizontal overflow.

---

## 🚀 Building & Flashing Firmware

Compile and flash using `arduino-cli`:

```bash
# Compile firmware
arduino-cli compile --fqbn esp32:esp32:esp32s3:PartitionScheme=huge_app,CDCOnBoot=cdc esp32_wled_lite/esp32_wled_lite.ino

# Flash directly to ESP32-S3 via USB-C
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:esp32s3:PartitionScheme=huge_app,CDCOnBoot=cdc esp32_wled_lite/esp32_wled_lite.ino
```

---

## 🌐 Web Studio & REST API

The ESP32 runs a full standalone web interface and REST API:
* **Local Wi-Fi Network:** `http://10.187.80.233` (or assigned DHCP lease)
* **Direct SoftAP:** `http://192.168.4.1` (SSID: `LumiOS-Light`, Pass: `12345678`)
* **mDNS URL:** `http://esp32-light.local`

| Endpoint | Method | Description |
| :--- | :--- | :--- |
| `/` | `GET` | Serves the standalone Chaos ESP32 Light Web Studio |
| `/status` | `GET` | Live telemetry (Wi-Fi, CPU temp, heap, uptime, distance, presence, servo, onboard RGB, game high scores) |
| `/set` | `GET` | Control lighting, OS apps, games (`game_id`, `game_action`), onboard RGB (`srv_rgb`, `rgb_mode`), BLE test keys (`ble_test`) |
| `/media` | `GET/POST`| Stream media metadata (`app`, `title`, `artist`, `pos`, `dur`, `status`) |
| `/art` | `POST` | Upload 64×64 1-bit album artwork (1024 hex chars = 512 bytes) |
| `/oled` | `GET/POST`| Query and customize OLED HUD modes, watch faces, visualizer styles, and contrast |
