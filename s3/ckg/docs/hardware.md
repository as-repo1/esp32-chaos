# Hardware Specifications & Pinout Architecture

This document details the physical hardware layer of the ESP32-S3 Ambilight & Smart Lighting ecosystem.

---

## 1. ESP32-S3 QFN56 SoC Architecture

The central controller is an **Espressif ESP32-S3** microcontroller featuring:
- **Processor**: Dual-core Xtensa® 32-bit LX7 CPU running at 240 MHz.
- **Memory**:
  - 512 KB Internal SRAM
  - 8 MB Octal SPI PSRAM (high-speed frame buffering)
  - 4 MB Quad SPI Flash
- **Wireless**: 2.4 GHz Wi-Fi 802.11 b/g/n + Bluetooth 5 (LE) HOGP Media Keyboard.
- **USB**: Native USB-CDC / JTAG controller on GPIO 19 / 20 (`/dev/ttyACM0`).

---

## 2. Complete GPIO Pin Allocation & Schematic

### ASCII Wiring Diagram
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
            |       |                | 800kHz WS2812B Signal          | (Black)
            | GPIO4 +----------+     |                                |
            |       |          |     |                                |
            | GPIO5 +-----+    |     |                                |
            |       |     |    |     |                                |
            | GPIO7 +--+  |    |     |                                |
            |       |  |  |    |     |                                |
            | GPIO6 +-)|--|----+     | I2C SCL (Clock)                |
            |       | ||  |    |     |                                |
            | GPIO8 +-)|--|----+     | I2C SDA (Data)                 |
            |       | ||  |    |     |                                |
            |  3V3  +-)|--|----+     | 3.3V Logic Rail                |
            +---+---+ ||  |    |     |                                |
                |     ||  |    |     |                                |
       3.3V Rail|     ||  |    |     |                                |
       +--------+     ||  |    |     |                                |
       |              ||  |    |     |                                |
   +---+---+          ||  |    |     |                                |
   |  VCC  |          ||  |    |     |                                |
   |       |          ||  |    |     |                                |
   | 1.3"  |          ||  |    |     |                                |
   | OLED  |  SDA <---+|  |    |     |                                |
   |SH1106 |  SCL <----+  |    |     |                                |
   |  GND  +--------------|----+-----|--------------------------------+
   +-------+              |    |     |                                |
                          |    |     |                                |
   +-------+              |    |     |                                |
   |  CLK  <--------------+    |     | (Phase A - Falling Interrupt)  |
   |  DT   <-------------------+     | (Phase B - Direction Sense)    |
   |  SW   <-------------------------+ (Momentary Push Button)        |
   |  +    <-- 3.3V Rail                                              |
   |  GND  +----------------------------------------------------------+
   | HW-040|                                                          |
   |Rotary |                                                          |
   +-------+                                                          |
                                                                      |
   +------------------------------------------------------------------+
   |                       WS2812B Addressable LED Strip              |
   |   [ +5V / 3V3 ] <--- Power (Red Wire)                            |
   |   [    DIN    ] <--- GPIO 1 (Green Wire)                         |
   |   [    GND    ] <--- Common Ground (White Wire) -----------------+
   +------------------------------------------------------------------+
```

| GPIO | Function | Protocol / Signal | Electrical Characteristics | Connected Component |
|---|---|---|---|---|
| **GPIO 1** | LED Data Output | WS2812B NRZ Serial (800 kHz) | Push-pull, `GPIO_DRIVE_CAP_3` (40 mA) | WS2812B Addressable LED Strip (DIN) |
| **GPIO 4** | Rotary Encoder A | Quadrature CLK | Input, Internal `INPUT_PULLUP` (~45 kΩ) | HW-040 Rotary Encoder (CLK) |
| **GPIO 5** | Rotary Encoder B | Quadrature DT | Input, Internal `INPUT_PULLUP` (~45 kΩ) | HW-040 Rotary Encoder (DT) |
| **GPIO 7** | Rotary Encoder SW | Push Button | Input, Internal `INPUT_PULLUP`, Active LOW | HW-040 Push Button (SW) |
| **GPIO 6** | I2C Clock | I2C SCL (400 kHz Fast Mode) | Open-drain, External 4.7 kΩ pull-up | SH1106 / SSD1306 128×64 OLED (SCL) |
| **GPIO 8** | I2C Data | I2C SDA (400 kHz Fast Mode) | Open-drain, External 4.7 kΩ pull-up | SH1106 / SSD1306 128×64 OLED (SDA) |
| **GND** | System Ground | 0V Reference | Common reference across ESP32, LEDs, PSU | All sub-modules |
| **5V / VIN**| System Power | DC 5.0V Input | High-current power rail | External 5V PSU & LED Strip VDD |

---

## 3. WS2812B 59-LED Addressable Strip

### Electrical & Power Calculations
- **LED Count**: 59 pixels (GRB color order, WS2812B-B integrated 5050 IC).
- **Supply Voltage**: 5.0 V DC (operating range 4.5 V to 5.5 V).
- **Current Draw per LED**:
  - Full White (`#FFFFFF` @ 100% Brightness): ~60 mA (20 mA Red + 20 mA Green + 20 mA Blue).
  - Maximum Worst-Case Strip Load: $59 \times 60\,\text{mA} = 3.54\,\text{A}$.
  - Typical Dynamic Cinema Ambilight Load: ~1.0 A to 1.5 A.
  - Standby Quiescent Current: ~1 mA per IC ($59\,\text{mA}$ total when LEDs are OFF).

### Signal Integrity & GPIO Drive Strength
To ensure glitch-free transmission over long signal lines without reflection or ringing:
```cpp
// Explicitly elevate GPIO 1 output drive capability to 40mA:
gpio_set_drive_capability(GPIO_NUM_1, GPIO_DRIVE_CAP_3);
```
- A 330Ω to 470Ω series resistor should be inserted between GPIO 1 and DIN if data wires exceed 20 cm.
- A 1000 µF 6.3V/10V electrolytic capacitor should be placed across the 5V and GND rail near the strip inlet.

---

## 4. HW-040 Rotary Encoder & Switch

### Quadrature Decoding
The HW-040 provides 20 detents per full 360° rotation:
- **CLK (GPIO 4)**: Transitions state whenever rotated.
- **DT (GPIO 5)**: Phase-shifted by 90° relative to CLK; inspecting DT on a CLK falling edge gives rotation direction:
  - If `DT == HIGH` on falling CLK edge: Clockwise (CW) rotation (Increase brightness).
  - If `DT == LOW` on falling CLK edge: Counter-Clockwise (CCW) rotation (Decrease brightness).
- **SW (GPIO 7)**: Momentary tactile switch connected to ground. Pressing toggles Master Power (ON/OFF).

---

## 5. 1.3" I2C OLED Display (SH1106 / SSD1306)

- **Resolution**: 128 × 64 pixels monochrome.
- **I2C Address**: `0x3C` (default 7-bit address).
- **Clock Speed**: 400 kHz Fast-mode I2C (`Wire.setClock(400000)`).
- **Bus Contention Mitigation**: Display refreshes take ~20 ms over I2C. During live cinema ambilight streaming, OLED status refreshes are throttled to once every 200 ms to preserve 60 FPS WS2812B throughput.
