# C3-Mini Hardware Wiring & Pinout Guide

## 1. Quick Pinout Reference (ESP32-C3 SuperMini)

### View: USB-C at TOP (Left-Right Swapped)

```
                        +-----[USB-C]---+
 (UART TX / Free) GPIO 21 -| [ ]       [ ] |-- GPIO 4  (I2S DIN)
 (UART RX / Free) GPIO 20 -| [ ]       [ ] |-- GPIO 3  (I2S LRC/WS)
      (Touch OUT) GPIO 10 -| [ ]       [ ] |-- GPIO 2  (I2S BCLK)
    (BOOT Button) GPIO 9  -| [ ]       [ ] |-- GPIO 1
(Internal Blue LED) GPIO 8-| [ ]       [ ] |-- GPIO 0  (DRV8833 IN4)
    (DRV8833 IN3) GPIO 7  -| [ ]       [ ] |-- 3.3V
    (DRV8833 IN2) GPIO 6  -| [ ]       [ ] |-- GND
    (DRV8833 IN1) GPIO 5  -| [ ]       [ ] |-- 5V (VIN)
                        +---------------+
                           [ Antenna ]
```

### View: Horizontal (USB-C on RIGHT - Exactly as on your Breadboard photo)

```
         (DRV8833 IN1) (DRV8833 IN2) (DRV8833 IN3) (Blue LED) (BOOT)  (Touch)
            GPIO 5        GPIO 6        GPIO 7     GPIO 8    GPIO 9   GPIO 10   GPIO 20   GPIO 21
             [ ]           [ ]           [ ]        [ ]       [ ]       [ ]       [ ]       [ ]
       +---------------------------------------------------------------------------------------+
[Ant]  |                                                                                       | [USB-C]
       +---------------------------------------------------------------------------------------+
             [ ]           [ ]           [ ]        [ ]       [ ]       [ ]       [ ]       [ ]
           5V (VIN)        GND          3.3V       GPIO 0    GPIO 1   GPIO 2    GPIO 3    GPIO 4
                                                (DRV IN4)           (I2S BCLK) (I2S LRC) (I2S DIN)
```

---

## 2. Subsystem Wiring Details

### A. Audio: MAX98357A I2S Amplifier & Speaker
* **Power & Data:**
  * `VIN`  --> **5V** on ESP32-C3 (or 5V rail from Buck Converter)
  * `GND`  --> **GND** on ESP32-C3
  * `BCLK` --> **GPIO 2**
  * `LRC`  --> **GPIO 3**
  * `DIN`  --> **GPIO 4**
* **Configuration:**
  * `GAIN` --> **Leave disconnected** (floating defaults to 12dB gain; connect to GND for 9dB if too loud)
  * `SD`   --> **Leave disconnected** (mixes Left + Right into Mono)
* **Speaker Output:**
  * `+` (terminal) --> Speaker wire 1
  * `-` (terminal) --> Speaker wire 2
  * *(Warning: Do NOT connect speaker wires to GND!)*

---

### B. Motor Driver: DRV8833 (HW-627) & Micro Stepper
* **Logic Inputs (from ESP32-C3):**
  * `IN1`  --> **GPIO 5**
  * `IN2`  --> **GPIO 6**
  * `IN3`  --> **GPIO 7**
  * `IN4`  --> **GPIO 0**
* **Power & Enable:**
  * `VCC / VM` --> **5V** (from Buck Converter or USB 5V)
  * `GND`      --> **GND** (Common Ground)
  * `ULT / SLP` --> **3.3V or 5V** (Wake up the driver; pulling LOW puts it to sleep)
* **Stepper Motor Outputs:**
  * `OUT1` --> Motor Coil A (Lead 1)
  * `OUT2` --> Motor Coil A (Lead 2)
  * `OUT3` --> Motor Coil B (Lead 1)
  * `OUT4` --> Motor Coil B (Lead 2)

> **Identifying Stepper Motor Coils:**
> The 4 wires from the optical sled stepper consist of 2 isolated coils (approx. 10Ω - 30Ω each).
> - Use a multimeter continuity/resistance mode to find the 2 pairs that are connected to each other.
> - Pair 1 goes to OUT1 & OUT2.
> - Pair 2 goes to OUT3 & OUT4.
> - If the motor hums/vibrates instead of moving smoothly, swap OUT1 and OUT2!

---

### C. Touch Sensor: TTP223 Capacitive Module
* `VCC` --> **3.3V** (powers the module at 3.3V logic levels)
* `GND` --> **GND**
* `OUT` --> **GPIO 10** (outputs HIGH when touched)

---

### D. Power Supply: LM2596 Buck Converter (For Standalone Battery/Adapter)
> ⚠️ **CRITICAL SAFETY STEP BEFORE CONNECTING:**
> 1. Connect your battery / 9V–12V power supply to `IN+` and `IN-`.
> 2. Put a multimeter on `OUT+` and `OUT-`.
> 3. Turn the tiny brass screw on the blue trimpot counter-clockwise until output is **EXACTLY 5.0V**.
> 4. Only then connect `OUT+` to the project's 5V rail!

* **Bench Prototyping Mode:**
  * You can skip the buck converter for initial testing and simply power everything via the **ESP32-C3 USB-C cable** (the 5V pin on the ESP32 outputs USB 5V).
