# 📌 Hardware Pin Diagram & Complete Wiring Specification

**Project:** LumiOS / Chaos ESP32 Light  
**Controller:** ESP32-S3-DevKitC-1 N16R8 (Dual USB-C, CH343 UART Bridge)  
**Display:** 1.3" I2C SH1106 / SSD1306 OLED (128×64)  
**Sensors & Actuators:** HC-SR04 Ultrasonic Sonar Radar, SG90 Servo Sweeper, Speaker Tone FX, TTP223 Touch, Free IO10  
**Lighting:** WS2812B Addressable LED Strip (59 LEDs Calibrated)  

---

## 📑 Table of Contents

1. [Quick Reference Pinout Table](#1-quick-reference-pinout-table)
2. [ESP32-S3 DevKit Physical Board Pinout Map](#2-esp32-s3-devkit-physical-board-pinout-map)
3. [Master System ASCII Interconnection Schematic](#3-master-system-ascii-interconnection-schematic)
4. [Per-Module Visual Pin Diagrams & Wiring Specifications](#4-per-module-visual-pin-diagrams--wiring-specifications)
   - [Module 1: WS2812B Addressable LED Strip](#module-1-ws2812b-addressable-led-strip)
   - [Module 2: 1.3" SH1106 I2C OLED Display](#module-2-13-sh1106-i2c-oled-display)
   - [Module 3: HC-SR04 Ultrasonic Sonar Sensor](#module-3-hc-sr04-ultrasonic-sonar-sensor)
   - [Module 4: Free Expansion Pin IO10 & Ultrasonic Radar Features](#module-4-free-expansion-pin-io10--ultrasonic-radar-features)
   - [Module 5: 8Ω Miniature Speaker (Sound FX Engine)](#module-5-8ω-miniature-speaker-sound-fx-engine)
   - [Module 6: SG90 Micro Servo Motor](#module-6-sg90-micro-servo-motor)
   - [Module 7: TTP223 Capacitive Touch Sensor Button](#module-7-ttp223-capacitive-touch-sensor-button)
   - [Module 8: Tactile Navigation & BLE Mode Buttons](#module-8-tactile-navigation--ble-mode-buttons)
   - [Module 9: USB-C to 3.5mm Audio Adapter](#module-9-usb-c-to-35mm-audio-adapter)
5. [Power Distribution & Grounding Architecture](#5-power-distribution--grounding-architecture)
6. [Hardware Troubleshooting & Verification Checklist](#6-hardware-troubleshooting--verification-checklist)

---

## 1. Quick Reference Pinout Table

> ⚡ **Dynamic Web Remapping (LumiOS v2):** While the pinout below represents the factory default hardware wiring, **all 13 GPIO assignments can be customized and remapped dynamically via the Web Studio** (`Settings -> GPIO Pin Customization`) or via the REST API (`GET /set?pin_led=...`). Custom pinouts are stored in non-volatile flash (`lumios_pins`) and applied automatically on boot! Factory defaults can be restored at any time via `GET /set?pin_reset=1`.

| Peripheral Module | Module Pin | ESP32-S3 Pin Label | GPIO Number | Voltage Rail | Wire Color | Signal Description & Electrical Specs |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **WS2812B Strip** | `DIN` | `IO1` | **GPIO 1** | 3.3V Logic | Green | 800 kHz NRZ (`GPIO_DRIVE_CAP_1`, 10mA slew rate — flicker-free) |
| **WS2812B Strip** | `5V` / `+` | `5V` / `VIN` | `5V` Rail | **5.0V DC** | Red | 5.0V DC high-current rail (1.0A clamp in firmware) |
| **WS2812B Strip** | `GND` / `-` | `GND` | `GND` | **0V Ref** | Black / White | Common Ground reference with ESP32 |
| **HC-SR04 Sonar** | `TRIG` | `IO2` | **GPIO 2** | 3.3V Logic | White | 10µs TTL Trigger pulse output |
| **HC-SR04 Sonar** | `ECHO` | `IO3` | **GPIO 3** | 3.3V Logic | Gray | Echo pulse input (20ms timeout, ADC1_CH2 safe) |
| **HC-SR04 Sonar** | `VCC` & `GND` | `5V` & `GND` | `5V` Rail | **5.0V DC** | Red & Black | Standard HC-SR04 requires 5V power |
| **Nav Button LEFT** | Terminal A | `IO4` | **GPIO 4** | 3.3V Logic | Yellow | Move Left / Prev Card (`INPUT_PULLUP`, Active LOW) |
| **Nav Button RIGHT**| Terminal A | `IO5` | **GPIO 5** | 3.3V Logic | Green | Move Right / Next Card (`INPUT_PULLUP`, Active LOW) |
| **OLED Display** | `SCL` | `IO6` | **GPIO 6** | 3.3V Logic | Yellow | Hardware I2C Clock (400 kHz Fast Mode) |
| **Nav Button SELECT**| Terminal A| `IO7` | **GPIO 7** | 3.3V Logic | Purple | Select / Open App / Confirm (`INPUT_PULLUP`, Active LOW) |
| **OLED Display** | `SDA` | `IO8` | **GPIO 8** | 3.3V Logic | Blue | Hardware I2C Data (400 kHz Fast Mode) |
| **OLED VCC & GND** | `VCC` & `GND`| `3V3` & `GND`| `3.3V` Rail| **3.3V DC** | Red & Black | SH1106 display logic power & common ground |
| **BLE Mode Button** | Terminal A | `IO9` | **GPIO 9** | 3.3V Logic | Blue | Dedicated BLE Profile Switcher (`INPUT_PULLUP`, Active LOW) |
| **Free Expansion** | User Header | `IO10` | **GPIO 10** | 3.3V ADC1 | Free | Unallocated expansion pin (ADC1_CH9 — analog-safe, Wi-Fi safe) |
| **SG90 Servo PWM** | `PWM` (Orange)| `IO12` | **GPIO 12** | 3.3V Logic | Orange | 50Hz PWM angle signal (14-bit resolution, 0°–180°) |
| **SG90 Servo Power**| `+` & `-` | `5V` & `GND` | `5V` Rail | **5.0V DC** | Red & Brown | 5V motor power (do NOT power from 3.3V rail) |
| **Touch Button** | `SIG` / `OUT` | `IO13` | **GPIO 13** | 3.3V Logic | Orange | TTP223 Capacitive Touch (Context Back / Home Exit) |
| **Touch VCC & GND** | `VCC` & `GND`| `3V3` & `GND`| `3.3V` Rail| **3.3V DC** | Red & Black | 3.3V logic supply |
| **Speaker Audio** | `+` (Audio IN)| `IO14` | **GPIO 14** | 3.3V PWM | Red | Non-blocking LEDC PWM Sound FX Engine (Ticks, Chirps, Jingle)|
| **Speaker Audio** | `-` (Ground) | `GND` | `GND` | **0V Ref** | Black | Ground return path |
| **Onboard RGB LED**| Internal NeoPixel| `IO48`| **GPIO 48** | Onboard 3.3V| Internal | Multi-State Status Monitor, Audio Beat VU Pulse & Game FX Beacon |

---

## 2. ESP32-S3 DevKit Physical Board Pinout Map

```text
                           [ESP32-S3-DevKitC-1 N16R8]
                                +---------------+
                                |  [ USB-C 1 ]  |  <-- COM (CH343 UART Bridge - Flash/Logs)
                                |  [ USB-C 2 ]  |  <-- USB (Native USB-OTG/JTAG)
                                +---------------+
                     +-------------------------------------+
                     | [RST]                         [BOOT]|
                     |                                     |
           3.3V Rail | 3V3                             GND | Common Ground (All modules)
           3.3V Rail | 3V3                             TX0 | (GPIO 43)
        (Active LOW) | EN                              RX0 | (GPIO 44)
    [Nav Button L]   | IO4                             IO1 | [WS2812B DIN] (800kHz NRZ)
    [Nav Button R]   | IO5                             IO2 | [HC-SR04 TRIG] (10µs pulse)
    [OLED I2C SCL]   | IO6                             IO3 | [HC-SR04 ECHO] (Echo return)
    [Nav Button SEL] | IO7                            IO38 | (Internal / Unused)
    [OLED I2C SDA]   | IO8                            IO39 | (Internal / Unused)
    [BLE Mode Button]| IO9                            IO40 | (Internal / Unused)
    [Free IO10/ADC1] | IO10                           IO41 | (Internal / Unused)
                     | IO11                           IO42 | (Internal / Unused)
    [SG90 Servo PWM] | IO12                            IO2 | 
    [Touch TTP223]   | IO13                            IO1 | 
    [Speaker Audio]  | IO14                            GND | Common Ground
     5.0V Power Rail | 5V / VIN                        GND | Common Ground
                     +-------------------------------------+
```

> [!IMPORTANT]
> **Dual USB-C Ports Note:**
> * **COM Port (CH343 UART Bridge):** Always plug your computer into this port for flashing firmware via `/dev/ttyACM0` and reading serial telemetry logs.
> * **USB Port (Native OTG):** Direct connection to ESP32 silicon; keep unplugged during development.

---

## 3. Master System ASCII Interconnection Schematic

```text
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
               | GPIO10+--|--|----+     | Free Expansion Header (ADC1)   |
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

## 4. Per-Module Visual Pin Diagrams & Wiring Specifications

---

### Module 1: WS2812B Addressable LED Strip

The 59-LED strip acts as ambient backlighting, audio visualizer bar, and status indicator.

```text
               WS2812B 59-LED Strip (Front View)
    +----------------------------------------------------------+
    |  [ +5V ] ---------------------> Connect to 5V / VIN Rail | (Red wire)
    |  [ DIN ] <-------------------- Connect to GPIO 1         | (Green wire)
    |  [ GND ] ---------------------> Connect to Common Ground | (White/Black wire)
    |          ===> Direction of Data Arrow ===>               |
    +----------------------------------------------------------+
```

* **Data Line:** Connect to **GPIO 1**.
* **Electrical Safety:** Firmware configures `GPIO_DRIVE_CAP_1` (10mA) on GPIO 1 to suppress high-frequency ringing and inductive reflections, preventing LED flicker.
* **Orientation:** Always wire to the **DIN** (Data IN) side. Arrows on the flexible PCB point downstream away from the ESP32.
* **Power Supply:** Connect `+` to the **5V** power rail. Never power 59 LEDs from the ESP32 3.3V pin.

---

### Module 2: 1.3" SH1106 I2C OLED Display

Dedicated 128×64 monochrome OLED rendering the LumiOS horizontal carousel, watch faces, and HUDs.

```text
                   1.3" I2C SH1106 OLED Display
                     +------------------------+
                     |   128 x 64 Monochrome  |
                     |                        |
                     |      LumiOS Screen     |
                     |                        |
                     +------------------------+
                       |    |      |     |
                      GND  VCC    SCL   SDA
                       |    |      |     |
                       |    |      |     +---> Connect to GPIO 8
                       |    |      +---------> Connect to GPIO 6
                       |    +----------------> Connect to 3.3V Rail
                       +---------------------> Connect to Common Ground
```

* **I2C Bus:** Hardware I2C on **SDA = GPIO 8**, **SCL = GPIO 6**.
* **Bus Speed:** 400 kHz Fast-Mode I2C.
* **Power:** Connect VCC strictly to the **3.3V Rail**. Connecting to 5V will degrade the SH1106 controller.

---

### Module 3: HC-SR04 Ultrasonic Sonar Sensor

Provides non-contact hand-wave gesture detection (wave = Next Track, hover = Play/Pause) and desk proximity sensing.

```text
                     HC-SR04 Ultrasonic Sensor
                      +----------------------+
                      |  ( T )        ( R )  |
                      | Transmit     Receive |
                      +----------------------+
                         |    |      |    |
                        VCC  Trig   Echo GND
                         |    |      |    |
                         |    |      |    +--> Connect to Common Ground
                         |    |      +-------> Connect to GPIO 3 (Echo Return)
                         |    +--------------> Connect to GPIO 2 (10µs Trigger)
                         +-------------------> Connect to 5V Rail
```

* **VCC:** Connect to the **5V Rail** (standard HC-SR04 transducers need 5V for reliable sound wave emission).
* **Trig (Trigger):** Connect to **GPIO 2** (ESP32 sends 10µs TTL pulse).
* **Echo (Return):** Connect to **GPIO 3** (ESP32 measures pulse duration in microseconds).
* **Gesture Range:** Wave detection operates within $3\text{ cm} \dots 15\text{ cm}$.

---

### Module 4: Free Expansion Pin IO10 & Ultrasonic Radar Engine 2.0

GPIO 10 is an unallocated, analog-capable pin reserved for user expansion (e.g. microphone ADC, photoresistor, rotary encoder, or secondary sensor).

```text
                     GPIO 10 Expansion Header
                       +---------------------+
                       |   Free GPIO 10      |
                       |  (ADC1_CH9 Safe)    |
                       +---------------------+
                          |           |
                        Signal       GND
                          |           |
                          +---> Connect to user peripheral
                          +---> ADC1 Channel 9 (Wi-Fi safe, no analog dropouts)
```

#### 🦇 Ultrasonic Flagship Multi-Role Architecture:
In LumiOS MVP-v2, the **HC-SR04** sensor (GPIO 2 & 3) serves as a multi-role radar hub:
1. **Touchless Air-Fader (Dimmer & Volume):** Hover hand 5cm–35cm above the sensor to smoothly fade LED brightness (5%–100%) or adjust host media volume via BLE HID.
2. **Smart Desk Presence Radar & Eco-Sleep:** Detects user presence (<65cm radius). Automatically restores full OLED contrast upon sitting down; dims OLED to 20 after 60s idle to protect against burn-in.
3. **Gesture Engine 2.0:** Wave (<550ms, 3–18cm) = Next Track; Double Wave (<750ms) = Previous Track; Hover (>700ms) = Play/Pause.
4. **SG90 Autonomous Radar Sweeper:** Sweeps $15^\circ \leftrightarrow 165^\circ$ tracking obstacles and rendering an authentic circular polar radar HUD on OLED.

---

### Module 5: 8Ω Miniature Speaker (Sound FX Engine)

Crisp non-blocking acoustic feedback for navigation ticks, select beeps, mode switches, alarms, and startup jingle.

```text
                      8Ω Miniature Speaker
                           /─────────\
                          │     ◎     │
                           \─────────/
                             │     │
                            ( + ) ( - )
                             │     │
                             │     +---------> Connect to Common Ground
                             +---------------> Connect to GPIO 14 (LEDC PWM)
```

* **Positive Terminal (+):** Connect to **GPIO 14**.
* **Negative Terminal (-):** Connect to **GND** (Common Ground).
* **Drive Mechanism:** Driven by ESP32 LEDC PWM with hardware frequencies ($600\text{Hz} \dots 2400\text{Hz}$) generating rich square-wave tones.

---

### Module 6: SG90 Micro Servo Motor

Mechanical actuator for physical meters (volume gauge, plant moisture pointer, proximity radar).

```text
                         SG90 Micro Servo
                       +------------------+
                       |    [ Servo Arm ] |
                       |                  |
                       +------------------+
                             │  │  │
                             │  │  │ (3-Pin Ribbon Cable)
                             │  │  │
                Brown (GND)  │  │  │
                Red (+5V)    │  │  │
                Orange (PWM) │  │  │
                             │  │  │
                             │  │  +---------> Connect to GPIO 12 (50Hz PWM)
                             │  +------------> Connect to 5V Power Rail
                             +---------------> Connect to Common Ground
```

* **Orange Wire (PWM Signal):** Connect to **GPIO 12**.
* **Red Wire (Power):** Connect to **5V Rail**. Servos pull peak current during acceleration; never run from the 3.3V regulator.
* **Brown Wire (Ground):** Connect to **Common Ground**.
* **PWM Specs:** 50 Hz carrier ($20\text{ms}$ period), $0.5\text{ms} \dots 2.4\text{ms}$ pulse width for $0^\circ \dots 180^\circ$ sweep.

---

### Module 7: TTP223 Capacitive Touch Sensor Button

Red PCB capacitive sensor button used for instantaneous context Back / Carousel Exit, or quick Play/Pause.

```text
                     TTP223 Touch Sensor (Red Module)
                       +------------------------+
                       |        [ TOUCH ]       |
                       |       Sensory Pad      |
                       +------------------------+
                          |        |        |
                         VCC      GND      I/O
                          |        |        |
                          |        |        +-> Connect to GPIO 13
                          |        +----------> Connect to Common Ground
                          +-------------------> Connect to 3.3V Rail
```

* **I/O (Signal):** Connect to **GPIO 13**.
* **VCC & GND:** Connect to **3.3V** and **GND**.
* **Operation:** Logic HIGH when finger touches the red circle; LOW when untouched.

---

### Module 8: Tactile Navigation & BLE Mode Buttons

4 independent tactile momentary buttons for responsive, debounced LumiOS interaction.

```text
                     Tactile Push Button Wiring
                         +--------------+
                         |  [ Button ]  |
                         +--[1]----[2]--+
                             |      |
                             |      +--------> Connect to GPIO (4, 5, 7, or 9)
                             +---------------> Connect to Common Ground
```

| Button Function | ESP32 GPIO | Firmware Mode | Action Description |
| :--- | :--- | :--- | :--- |
| **LEFT Button** | **GPIO 4** | `INPUT_PULLUP` | Navigate Left / Previous Card / Vol Down / Copy |
| **RIGHT Button** | **GPIO 5** | `INPUT_PULLUP` | Navigate Right / Next Card / Vol Up / Paste |
| **SELECT Button** | **GPIO 7** | `INPUT_PULLUP` | Enter App / Confirm / Play/Pause / Mic Mute |
| **BLE MODE Button** | **GPIO 9** | `INPUT_PULLUP` | Cycle BLE Profiles (Media Dial $\rightarrow$ Mouse $\rightarrow$ Keyboard) |

* All buttons connect between their designated **GPIO** and **GND** (Active LOW). No external resistors needed; internal ESP32 pull-ups (~45 kΩ) are enabled in firmware.

---

### Module 9: USB-C to 3.5mm Audio Adapter

> [!NOTE]
> **Audio Dongle Explanation:**  
> The USB-C to 3.5mm headphone adapter contains an integrated USB audio DAC chip designed to receive digital USB packets from a smartphone or laptop.
> * **Best Use:** Connect the adapter to your **phone or laptop**, and use the ESP32-S3 as a **Bluetooth Media Dial** to wirelessly adjust volume, play/pause, and skip tracks.
> * For direct audio playback on the ESP32-S3 itself, sound tones are generated via the **LEDC PWM Sound FX Engine on GPIO 14** directly to your speaker.

---

## 5. Power Distribution & Grounding Architecture

```text
                  +--------------------------------+
                  |  External 5V 2A-3A PSU / USB   |
                  +---------------+----------------+
                                  |
            +---------------------+---------------------+
            |                                           |
       [ +5V / VIN ]                                 [ GND ]
            |                                           |
            +--> ESP32-S3 5V Input Pin                  +--> ESP32-S3 GND Pin
            |                                           |
            +--> WS2812B 5V / + Pin                     +--> WS2812B GND Pin
            |                                           |
            +--> HC-SR04 Sonar VCC Pin                  +--> HC-SR04 Sonar GND Pin
            |                                           |
            +--> SG90 Servo Red (+5V) Pin               +--> SG90 Servo Brown (GND) Pin
                                                        |
      [ ESP32-S3 3.3V LDO Output ]                      +--> OLED Display GND Pin
            |                                           |
            +--> OLED Display VCC Pin                   +--> TTP223 Touch GND Pin
            |                                           |
            +--> TTP223 Touch VCC Pin                   +--> Free Expansion Header GND
            |                                           |
            +--> Free Expansion Header 3.3V             +--> Speaker Negative (-) Pin
                                                        |
                                                        +--> All 4 Push Buttons (GND)
                                                        |
                                                        +--> (COMMON GROUND BUS)
```

> [!CAUTION]
> ### The Single Ground Rule
> Every single peripheral module (**ESP32-S3**, **WS2812B Strip**, **OLED**, **HC-SR04**, **Servo**, **Speaker**, **Touch Sensor**, and **Buttons**) **MUST** connect to a shared Common Ground (`GND`).
>
> An isolated or floating ground will cause:
> 1. High-frequency 800kHz WS2812B signal jitter, random flashes, or freeze.
> 2. I2C bus timeouts and OLED lockup.
> 3. False triggers on capacitive touch and ultrasonic distance reading spikes.

---

## 6. Hardware Troubleshooting & Verification Checklist

| Symptom | Probable Cause | Verification & Corrective Action |
| :--- | :--- | :--- |
| **LED strip flickers or shows noise** | Slew rate ringing or floating ground | Verify common ground wire is connected. Firmware sets 10mA drive on **GPIO 1** to prevent ringing. |
| **OLED display is blank (black)** | I2C pin reversal or address mismatch | Verify SCL is on **GPIO 6** and SDA is on **GPIO 8**. Ensure VCC is on **3.3V**. |
| **Sonar distance reads 999 cm / 0 cm** | Echo/Trig swapped or 3.3V power | Ensure Trig is on **GPIO 2** and Echo is on **GPIO 3**. Ensure HC-SR04 VCC is on the **5V rail**. |
| **ADC1 Expansion sensor frozen during Wi-Fi** | Analog sensor on ADC2 pin | Wire analog sensors to **GPIO 10** (`ADC1_CH9`). ADC1 operates independently of the Wi-Fi radio. |
| **Servo twitches or resets ESP32** | High inrush current on 3.3V pin | Power the SG90 servo from the **5V rail**, never from 3.3V. |
| **Speaker produces no sound** | Pin mismatch or muted in settings | Ensure speaker is on **GPIO 14**. Open the Settings App on OLED and verify Sound FX is set to `ON`. |
| **Buttons trigger erratic phantom clicks** | Floating input pins | Firmware enables internal pull-ups on **GPIO 4, 5, 7, 9**. Ensure button wires connect cleanly to GND when pressed. |
| **Touch button triggers continuously** | Power rail noise or module setting | Power TTP223 from **3.3V**. Ensure signal goes to **GPIO 13**. |
