# ESP32-S3 TFT + Joystick Test

Configured for **ESP32-S3** connected via CH343 UART (`/dev/ttyACM0`).

## Wiring

### SPI TFT Display
| TFT Pin | Function | ESP32-S3 GPIO |
| :--- | :--- | :---: |
| `CS` | Chip Select | `38` |
| `RST` | Reset | `39` |
| `A0` | Data/Command (`DC`/`RS`) | `40` |
| `SDA` | SPI MOSI | `41` |
| `SCK` | SPI Clock | `42` |
| `VCC` / `LED` | Power / Backlight | `3.3V` |
| `GND` | Ground | `GND` |

### Analog Joystick
| Joystick Pin | ESP32-S3 GPIO | Hardware Note |
| :--- | :---: | :--- |
| `VRx` (`X`) | `20` | `ADC2_CH9` (also `USB_D+` when OTG enabled) |
| `VRy` (`Y`) | `21` | **Warning:** `GPIO 21` has **no SAR ADC** on ESP32-S3 (digital fallback only). Move `Y` to an `ADC1` pin (`GPIO 1`–`10`) for full analog readings. |
| `SW` | `47` | Digital switch (`INPUT_PULLUP`, active `LOW`) |

### Wi-Fi & HTTP Telemetry
- Connects automatically in `WIFI_STA` mode to `Airtel_a204`.
- Serves live JSON telemetry at `http://<device-ip>/`.

## Build & Upload (`arduino-cli`)

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=default /home/chaos/coding/esp32/s3/s3_tft_joystick_test
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=default /home/chaos/coding/esp32/s3/s3_tft_joystick_test
```

## Serial Commands (`115200` baud)
- `STATUS` — Print chip, Wi-Fi, TFT, and joystick pin/ADC status
- `TEST` — Run TFT 6-color bar test and report render time
- `WIFI <ssid> <password>` — Connect to a different Wi-Fi network
- `ST7735`, `ST7735G`, `ST7735R`, `ST7735_144`, `ST7789`, `ST7789_320` — Switch display controller/resolution
- `ROT <0..3>` — Set display rotation
- `XPIN <gpio>`, `YPIN <gpio>`, `SWPIN <gpio>` — Remap joystick pins at runtime
