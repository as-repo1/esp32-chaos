# Hardware & Wiring Guide (ESP32-C3 SuperMini)

Complete electrical wiring diagrams, pin assignments, LiPo battery monitoring setup, charging notes, and hardware troubleshooting for **Chaos Light**.

---

## 1. ESP32-C3 SuperMini Pinout Diagram

### USB-C at TOP

```text
                           +-----[USB-C]-----+
        (Free / UART TX)  GPIO 21 -| [ ]   [ ] |- GPIO 4   <-- OLED SCL (I2C Clock)
        (Free / UART RX)  GPIO 20 -| [ ]   [ ] |- GPIO 3   <-- OLED SDA (I2C Data)
                  (Free)  GPIO 10 -| [ ]   [ ] |- GPIO 2   <-- WS2812B LED DIN
           (BOOT Button)  GPIO 9  -| [ ]   [ ] |- GPIO 1   <-- Optional Joystick VRy
   (Onboard Blue LED)*    GPIO 8  -| [ ]   [ ] |- GPIO 0   <-- Bat Divider (1:1) / Joy VRx
                  (Free)  GPIO 7  -| [ ]   [ ] |- 3.3V     <-- OLED VCC + TTP223 VCC
   (Top Touch TTP223)     GPIO 6  -| [ ]   [ ] |- GND      <-- Common Ground
   (Push Button / Joy SW) GPIO 5  -| [ ]   [ ] |- 5V (VIN) <-- LED 5V + Charger OUT+ Switch
                           +-----------------+
                               [ Antenna ]
```

> \* **Note on Onboard LEDs:** `GPIO 8` is the programmable onboard blue LED (intentionally left untouched by firmware). Any constant red glow on the ESP32-C3 SuperMini PCB is a hardwired **3.3V power indicator LED** connected directly across the `3.3V` rail (cannot be switched off in software; only removable physically or darkened if undesired).

---

## 2. Subsystem Wiring Tables

### A. 1.3" SH1106 I2C OLED (`128×64`)
| OLED Pin | ESP32-C3 Pin | Firmware Constant (`config.h`) |
|---|---|---|
| `VCC` | `3.3V` | — |
| `GND` | `GND` | — |
| `SDA` | `GPIO 3` | `OLED_SDA_PIN 3` |
| `SCL` / `SCK` | `GPIO 4` | `OLED_SCL_PIN 4` |

- Supports both `0x3C` (default) and `0x3D` I2C addresses (auto-probed at boot).
- Software applies exact SH1106 `0x02` column offset page flushing (`132`-column controller mapped cleanly to `128×64`).

---

### B. WS2812B Addressable LED Strip
| Strip Pin | Connection | Firmware Default |
|---|---|---|
| `DIN` (`DI`) | `GPIO 2` (optional `330 Ω` series resistor near strip) | `DEFAULT_LED_PIN 2` (`pin` configurable) |
| `+5V` | `5V` rail (external `5V` / battery boost or USB `5V` for moderate LEDs) | `DEFAULT_LED_COUNT 59`, `DEFAULT_MAX_MA 1200` |
| `GND` | `GND` (shared common ground with ESP32-C3!) | — |

> **Current Limiting:** Set `Power Limit` (`800 mA` USB Safe, `1200 mA` Balanced, `2000 mA` High, or `Unlimited`) in Web Studio Setup to match your power supply / laptop USB port.

---

### C. Top Capacitive Touch Sensor (`TTP223` — Pet Mochi)
| `TTP223` Pin | ESP32-C3 Pin | Notes |
|---|---|---|
| `VCC` | `3.3V` | Do **not** power from `5V` if logic pin goes straight into `3.3V` GPIO |
| `GND` | `GND` | Common ground |
| `I/O` | `GPIO 6` | `DEFAULT_TOUCH_PIN 6` (`INPUT_PULLDOWN`, auto idle-level detection) |

- Mount the `TTP223` pad under/on top of your enclosure lid above the OLED display so you can pet **Mochi** directly on top of the screen.
- Firmware includes `isTouchPinConflict()`, automatically blocking reserved pins (`GPIO 0, 2, 3, 4, 5, 8`) and self-healing back to `GPIO 6` on conflict.

---

### D. Single Push Button / Optional HW-504 Analog Joystick

#### Single Push Button Mode (Default / Recommended Compact Build)
| Button Lead | ESP32-C3 Pin | Notes |
|---|---|---|
| Pin 1 | `GPIO 5` | Uses internal `INPUT_PULLUP` (`JOY_SW_PIN 5`) |
| Pin 2 | `GND` | Active LOW press |

#### Optional HW-504 Analog Joystick Mode
Switch **Physical Control** -> `HW-504 Joystick (X0 Y1)` in Web UI Setup or OLED Setup Item `12`:
| HW-504 Pin | ESP32-C3 Pin | Notes |
|---|---|---|
| `+5V` | `3.3V` | Power at `3.3V` so `VRx`/`VRy` stay within `0–3.3V` ADC range |
| `GND` | `GND` | Common ground |
| `VRx` | `GPIO 0` | Disables Battery ADC when joystick is active (`JOY_X_PIN 0`) |
| `VRy` | `GPIO 1` | `JOY_Y_PIN 1` |
| `SW` | `GPIO 5` | `JOY_SW_PIN 5` |

---

## 3. LiPo Battery, Charger Module, Power Switch & Voltage Divider (`GPIO 0`)

### Safe Power & Switch Wiring
When powering portable builds from a **LiPo battery + charger/boost module** (such as TP4056 + boost or integrated LiPo UPS module with `OUT+` / `OUT-` feeding `5V` / `GND`):

1. **Battery (`B+` / `B-`)** -> Charger Module **`B+` / `B-`** pads.
2. **Power Cutoff Switch** -> Put your miniature SPST toggle/slide switch inline between **Charger Module `OUT+`** and **ESP32-C3 `5V` (`VIN`)** (or `B+` cutoff if your module allows, cutting `OUT+ -> 5V` isolates the ESP32 completely while still allowing USB charging through the module).
3. **Common Ground** -> Charger Module `OUT-` -> ESP32-C3 `GND`.

---

### Battery Voltage Divider Wiring on `GPIO 0` (`1:1` Equal-Resistor Divider)

Because ESP32-C3 ADC pins cannot safely measure above `~3.1V` (`ADC_11db`) while a LiPo reaches **`4.20V`** (or **`5.0V`** on module `OUT+`), firmware reads **`BAT_ADC_PIN` (`GPIO 0`)** through a **1:1 voltage divider** and multiplies by **`2.0`**:

```text
  Sensed Rail (+)*  ----[ R1 (e.g. 100kΩ or 50kΩ) ]----+----> GPIO 0 (ESP32-C3)
  (LiPo B+ or OUT+)                                    |
                                                   [ R2 (same Ω as R1) ]
                                                       |
  GND -------------------------------------------------+----> GND (ESP32-C3)
```

> **Using Parallel `100kΩ` Resistors:** If you pair two `100kΩ` resistors in parallel per leg (`100kΩ || 100kΩ = 50kΩ`), **one `50kΩ` pair goes from `+` to `GPIO 0`** (upper leg `R1`), and **the second equal resistor/pair goes from `GPIO 0` to `GND`** (lower leg `R2`). The shared **midpoint** connects to **`GPIO 0`**! Never short `+` directly to `GND`.

- **Direct Cell vs Module `OUT+`:**
  - Connecting `R1` to raw **`LiPo B+`** reads true LiPo discharge curve (`3.30V = 0%` to `4.18V = 100%` via lookup table `batMvToPct()`).
  - Connecting `R1` to **`OUT+` / `5V` pin** reads regulated `~5.0V` output (`100%` while regulated `5V` boost is steady, dropping when battery dips).
  - Do **not** wire `3.3V` pin to the divider — `3.3V` is regulated constant `3.3V` and will not reflect battery drain.

### Automatic Divider Detection (`setupBattery()`)
At boot, firmware probes `GPIO 0` with internal pull-down and pull-up micro-pulses (`setupBattery()`):
- If a `10kΩ–100kΩ` divider is connected (`(upMv - downMv) < 2650` and `downMv >= 220` and `2500 mV <= est <= 5500 mV`), OLED displays live **`batPct%`** (updated every `5s`).
- If `GPIO 0` is left floating (USB-only build), OLED cleanly displays **`--%`** without noisy random numbers.

---

### Mini LiPo Charging Time Note (Laptop USB Port)
Standard laptop USB ports supply up to **`500 mA`** (USB 2.0) / **`900 mA`** (USB 3.0). Most small TP4056 / mini LiPo charger modules ship with `R_prog = 1.2 kΩ` (`1 A` max charge current), which can charge tiny cells (`150 mAh – 400 mAh`) rapidly (`~20–45 minutes`) and run warm. For small LiPo cells under `500 mAh`, swapping `R_prog` (`TP4056` pin 2) to `2.4 kΩ–4.7 kΩ` reduces charge current to a gentler `~250–500 mA` (extending battery longevity).

---

## 4. Hardware Troubleshooting

| Symptom | Likely Cause & Fix |
|---|---|
| OLED shows **`--%`** even with resistors wired | `GPIO 0` midpoint isn't reaching `GPIO 0`, or resistors are >`220kΩ` / asymmetrical (`setupBattery()` requires `downMv >= 220 mV` and `(upMv - downMv) < 2650 mV`), or `Physical Control` is set to `HW-504 Joystick` (`GPIO 0` taken by `VRx`). Switch input mode to `Single Push Button` (`inMode = 1`) and reboot. |
| Touch sensor falsely triggers or ignores taps | Ensure `TTP223` `VCC` is on `3.3V`, `GND` is shared, and `I/O` is on `GPIO 6`. Reboot so `setupTouch()` calibrates `touchIdleLevel` cleanly (`Serial`: `[TOUCH] Top sensor ready on GPIO 6 (idle=LOW)`). |
| OLED screen blank at boot | Verify `SDA -> GPIO 3`, `SCL -> GPIO 4`, `VCC -> 3.3V`. Check Serial Monitor (`115200`) for `[OLED] SH1106 ready at 0x3C`. |
| Can't find device on Wi-Fi | Wait `10s` after boot for fallback AP **`Chaos-Light`** (`12345678`), connect, and browse `http://192.168.4.1/` -> open `⚙` Setup to enter your Wi-Fi SSID & password. |
| LED colors look swapped (e.g. Red shows Green) | Open `⚙` Setup -> change **Color Order** to `GRB` (typical for WS2812B) and click **Save**. |
