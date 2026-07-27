# 🏛️ Architecture: `chaos-arcade`

## Dual-Display Game System

`chaos-arcade` repurposes the `chaos-desky` hardware into a retro gaming console.

### Core Systems

1. **Input Manager (`input_manager.h`)**
   - Handles physical debounce on GPIO 25 & 26.
   - Detects `PRESSED`, `HELD` (with auto-repeat), and `COMBO` (simultaneous press).
   - Designed for low-latency gaming.

2. **Game Engine (`game_engine.h`)**
   - State machine: `MENU` -> `PLAYING` -> `PAUSED` -> `GAME_OVER`.
   - `Game` Interface: Abstract base class for all games, ensuring consistent integration.

3. **Display Wrappers (`display_tft.h`, `display_oled.h`)**
   - **TFT (128x160)**: Primary game rendering viewport.
   - **OLED (128x64)**: Secondary HUD (Score, Level, Lives).

4. **Sensor RNG (`sensors.h`)**
   - Uses environmental noise (DHT11 + BMP180) mixed with analog noise to create a true hardware random seed for games.
