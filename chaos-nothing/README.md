# 🕹️ chaos-arcade — ESP32 Dual-Display Retro Gaming Station

**`chaos-arcade`** is an advanced standalone ESP32 retro arcade companion built on a dual-display workstation setup. It converts an everyday desk setup into a responsive, hardware-seeded retro game console with zero extra components required. 

By running two screens simultaneously—a vibrant 1.8" ST7735 color TFT display as the gameplay screen and a crisp 0.96" SSD1306 OLED as a telemetry & HUD monitor—**chaos-arcade** delivers classic high-score chases right to your desktop.

---

## ✨ Key Features & Capabilities

- 🖥️ **Dual-Screen Division of Labor**:
  - **1.8" Color TFT LCD (ST7735, 128×160)**: Primary game rendering viewport running at ~30 FPS (`GAME_TICK_MS = 33`). Features color-coded block rendering, physics animation, and obstacle generation.
  - **0.96" Monochrome OLED (SSD1306, 128×64)**: Real-time Heads-Up Display (HUD) updating at 10 FPS (`HUD_TICK_MS = 100`). Continually broadcasts active score, progression level, game title, and WiFi signal status without interrupting main game animations!

- 🎮 **Built-in Arcade Launchpad & Game Library**:
  - 🧱 **TETRIS (Two-Button Engine)**: A complete 10×16 grid Tetris engine optimized for dual switches. Includes smooth tetromino shifting, rotation maneuvers, line-clearing score multipliers, and escalating fall speed per level.
  - 🦖 **DINO RUN (Endless Obstacle Jumper)**: An endless desert side-scroller inspired by classic browser offline games. Jump over multi-height cactus fields and duck under low flying hazards as overall run speed accelerates!

- 🕹️ **Low-Latency Dual Mechanical Switch Control Deck**:
  - Direct pull-up connections on **GPIO 25 (Left Switch)** and **GPIO 26 (Right Switch)** without external resistors.
  - Features an advanced gesture engine supporting instantaneous **Taps**, **Auto-Repeating Holds** (`150ms` rate for snappy left/right steering in Tetris), and simultaneous **Dual-Button Combos** for entering menus and game pauses.

- 🎲 **True Hardware RNG Entropy Engine**:
  - Leverages onboard environmental sensors (**DHT11** temperature & **BMP180/280** atmospheric pressure) combined with floating analog pin noise (`GPIO 34 & 35`) to seed `randomSeed()` on boot. No repetitive pseudo-random patterns—every obstacle and piece sequence is mathematically unique to your current room environment!

- 🌐 **Embedded LittleFS Web Dashboard & High-Score Vault**:
  - Saves your record high scores natively into persistent internal Flash memory via `LittleFS` (`/highscores.json`).
  - Runs an asynchronous, non-blocking HTTP dashboard (`http://<ESP32_IP>`) to view global leaderboard achievements from any mobile phone or computer!

---

## 🔌 Hardware Pin Mapping

| Component | Module Pin | ESP32 GPIO | Protocol | Power | Notes |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **TFT Display (ST7735)** | MOSI / SDA | `GPIO 13` | SPI | `3.3V` | Custom hardware SPI MOSI data |
| | SCK / SCL | `GPIO 14` | SPI | `3.3V` | Custom hardware SPI SCLK clock |
| | CS | `GPIO 15` | SPI | `3.3V` | Chip Select |
| | DC / A0 | `GPIO 16` | Control | `3.3V` | Data / Command register switch |
| | RST / RES | `GPIO 17` | Control | `3.3V` | Display reset pin |
| **OLED (SSD1306)** | SDA | `GPIO 21` | I2C | `3.3V` | Shared I2C Bus (`0x3C` address) |
| | SCL | `GPIO 22` | I2C | `3.3V` | Shared I2C Bus |
| **BMP180 / BMP280** | SDA | `GPIO 21` | I2C | `3.3V` | Shared I2C Bus (`0x77` / `0x76` address) |
| | SCL | `GPIO 22` | I2C | `3.3V` | Shared I2C Bus |
| **DHT11 Sensor** | DATA | `GPIO 4` | Digital IO | `3.3V` | Ambient temperature & humidity input |
| **Left Switch (Key 1)** | Signal | `GPIO 25` | Digital In | — | Wired directly to GND (`INPUT_PULLUP`) |
| **Right Switch (Key 2)** | Signal | `GPIO 26` | Digital In | — | Wired directly to GND (`INPUT_PULLUP`) |

---

## ⚡ Circuit Schematic & Architecture Diagram

```mermaid
graph TD
    ESP["ESP32 Microcontroller (240MHz Dual-Core)"]

    subgraph Dedicated_SPI_Bus ["SPI Bus (Game Viewport)"]
        ESP -- "GPIO 13 (MOSI)" --> TFT["1.8 inch Color TFT ST7735"]
        ESP -- "GPIO 14 (SCK)"  --> TFT
        ESP -- "GPIO 15 (CS)"   --> TFT
        ESP -- "GPIO 16 (DC)"   --> TFT
        ESP -- "GPIO 17 (RST)"  --> TFT
    end

    subgraph Shared_I2C_Bus ["Shared I2C Bus (HUD & Entropy)"]
        ESP -- "GPIO 21 (SDA)" --> OLED["0.96 inch OLED SSD1306"]
        ESP -- "GPIO 22 (SCL)" --> OLED
        ESP -- "GPIO 21 (SDA)" --> BMP["BMP180 / BMP280 Sensor"]
        ESP -- "GPIO 22 (SCL)" --> BMP
    end

    subgraph Mechanical_Controls ["Dual Mechanical Input Deck"]
        ESP -- "GPIO 25 (INPUT_PULLUP)" --> SW_L["Left Switch (D25)"] --> GND_SW["GND"]
        ESP -- "GPIO 26 (INPUT_PULLUP)" --> SW_R["Right Switch (D26)"] --> GND_SW
    end

    subgraph Digital_Sensors ["Digital IO & Entropy"]
        ESP -- "GPIO 4 (DATA)"  --> DHT["DHT11 Sensor"]
        ESP -. "GPIO 34 & 35 (Analog Read)" .-> NOISE["Floating Pin Entropy"]
    end
```

---

## 🚀 Building, Flashing & Running

1. **Compile & Upload Firmware to ESP32**:
   ```bash
   pio run -t upload
   ```
2. **Upload Embedded Web Dashboard to LittleFS Storage**:
   ```bash
   pio run -t uploadfs
   ```
3. **Connect & View Leaderboard**:
   Join the designated local WiFi network (default `Airtel_a204`) or connect to the failsafe Access Point (`ChaosArcade-AP`). Navigate to `http://<ESP32_IP>` in your web browser to check persistent high scores!
