# S3 Mini-OS (ST7735 + Analog Joystick Mouse + Onboard RGB LED)

Custom retro desktop environment tailored for `ESP32-S3-DevKitC-1 N16R8` with a `128×160 ST7735` SPI TFT, analog joystick cursor, and onboard WS2812 RGB LED (`GPIO 48`).

## Wiring

| Peripheral | Signal | ESP32-S3 GPIO |
| :--- | :--- | :---: |
| **Joystick** | `VCC` | `3V3` |
| **Joystick** | `GND` | `GND` |
| **Joystick** | `VRx` (X) | `GPIO 4` (`ADC1_CH3`) |
| **Joystick** | `VRy` (Y) | `GPIO 5` (`ADC1_CH4`) |
| **Joystick** | `SW` (Click) | `GPIO 47` (`INPUT_PULLUP`) |
| **ST7735 TFT** | `CS / RST / A0 / SDA / SCK` | `38 / 39 / 40 / 41 / 42` |
| **Onboard LED** | NeoPixel RGB | `GPIO 48` (internal) |

## Controls
- **Move thumbstick:** Moves mouse pointer (auto-calibrated on boot)
- **Short click (`SW`):** Left click / select / draw in Paint / pause in Breakout
- **Long press (`SW > 580ms`):** Context menu on Desktop, or Back/Close inside apps

## Built-in Apps
- **LED Studio (`GPIO 48`):** Modes (`Solid`, `Breathe`, `Rainbow`, `Cursor`, `Wi-Fi`, `Off`), color swatches, brightness levels (saved to NVS)
- **Paint:** Hold `SW` to draw on a PSRAM-backed canvas with 7 color swatches
- **Breakout:** Analog joystick paddle game with LED flash on brick hit
- **Calculator:** Clickable 4-function retro calculator
- **Sys & Joy:** Live hardware/Wi-Fi/ADC status, one-click `Calibrate`, `Rotate` (`0..3`), and `X/Y` invert toggles
