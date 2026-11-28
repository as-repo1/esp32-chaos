# 🏛️ Architecture & System Engineering — `chaos-arcade`

This document outlines the software engineering patterns, hardware state machines, memory footprints, and low-latency input design that power **`chaos-arcade`**.

---

## 🕹️ 1. Game Engine & Core State Machine

To guarantee zero-lag transitions between menus, gameplay, paused screens, and high-score saves, `chaos-arcade` relies on a highly modular finite state machine managed by `ChaosGameEngine`:

```mermaid
stateDiagram-v2
    [*] --> STATE_MENU: Boot / Init
    STATE_MENU --> STATE_PLAYING: Combo Press (Launch Game)
    STATE_PLAYING --> STATE_PAUSED: Combo Press (Pause Game)
    STATE_PAUSED --> STATE_PLAYING: Combo Press (Resume Game)
    STATE_PAUSED --> STATE_MENU: Left Hold (Quit to Menu)
    STATE_PLAYING --> STATE_GAME_OVER: Game Over Condition Triggered
    STATE_GAME_OVER --> STATE_MENU: Any Key Click / Transition
```

### Abstract `Game` Interface
Every standalone arcade title implemented within the project inherits from a unified virtual interface ([game_engine.h](file:///home/chaos/coding/esp32/new-idea/chaos-nothing/include/game_engine.h)):

```cpp
class Game {
public:
    virtual void init() = 0;
    virtual void update(InputState input) = 0;
    virtual void render() = 0;
    virtual void renderHUD() = 0;
    virtual bool isGameOver() = 0;
    virtual long getScore() = 0;
    virtual const char* getTitle() = 0;
};
```
This architecture makes adding future games (e.g., *Breakout*, *Space Invaders*) completely seamless—simply subclass `Game` and plug it into the active engine pointer!

---

## ⚡ 2. SPI Pin Binding & Display Driver Integration

One key technical requirement of the `chaos-desky` hardware profile is that the 1.8" TFT display uses **custom hardware SPI pins** (`GPIO 13` for MOSI and `GPIO 14` for SCLK/SCK) rather than the standard ESP32 VSPI defaults (`GPIO 23/18`).

To ensure standard graphics libraries communicate properly without dropping to slow software bit-banging or transmitting over detached pins, `GameTFTDisplay` explicitly binds the full pin matrix:

```cpp
// Explicit 5-argument constructor binding custom MOSI and SCK pins
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS_PIN, TFT_DC_PIN, TFT_MOSI_PIN, TFT_SCLK_PIN, TFT_RST_PIN);

// Global SPI initialization with mapped hardware routing
SPI.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
```

---

## 🎲 3. True Hardware Entropy Engine (Environmental & Analog Seed)

Classic arcade games rely heavily on unpredictability for block generation and obstacle spawning. Standard ESP32 applications using `random(min, max)` often produce identical pseudo-random loops across resets if seeded with a fixed timer.

`GameSensorManager` resolves this by aggregating environmental data from your room on boot to synthesize a **True Hardware Random Seed**:
$$\text{Entropy Seed} = (\text{Temp}_{\text{DHT11}} \times 100) \oplus (\text{Pressure}_{\text{BMP180}} \times 100) \oplus \text{AnalogRead}(34) \oplus \text{AnalogRead}(35) \oplus \mu\text{s}$$

```mermaid
graph LR
    DHT["DHT11 Temperature"] --> XOR1("XOR Hash Engine")
    BMP["BMP180 Atmospheric Pressure"] --> XOR1
    A34["Floating GPIO 34 Noise"] --> XOR1
    A35["Floating GPIO 35 Noise"] --> XOR1
    XOR1 --> SEED["randomSeed(finalSeed)"]
    SEED --> GAME["Unique Tetromino & Cactus Sequences!"]
```

---

## 🎮 4. Low-Latency Input Debounce & Hold-Repeat Dispatcher

Standard UI switches use slow debouncing (~35ms-50ms) and delay action triggering until button release to discern single vs. double taps. For fast-paced arcade gaming, this induces unacceptable input lag.

`GameInputManager` implements an agile gaming input pipeline:
- **Rapid Debounce**: Reduced to `20ms` (`INPUT_DEBOUNCE_MS`) for immediate responsiveness on press edges.
- **Instant Press Recognition**: Fires `INPUT_LEFT_PRESSED` immediately upon mechanical contact closure (`LOW` state) without waiting for release.
- **Auto-Repeat Gate**: When held down continuously, auto-repeat ticks (`INPUT_LEFT_HELD` / `INPUT_RIGHT_HELD`) trigger every `150ms` (`INPUT_REPEAT_MS`)—vital for navigating Tetris grids across wide horizontal moves or holding continuous speed runs!
- **Combo Priority Window**: A tight 50ms overlap filter intercepts simultaneous key closures to elevate inputs into an `INPUT_COMBO_PRESSED` system event without triggering unwanted moves.

---

## 📁 5. Directory & File Breakdown

```
chaos-nothing/
├── include/
│   ├── config.h              # Global pin definitions, WiFi network credentials, and timing targets
│   ├── input_manager.h       # Arcade gaming debounce switch manager with hold-repeat & combo detector
│   ├── display_tft.h         # Dedicated ST7735 SPI custom hardware wrapper & graphics utility pipeline
│   ├── display_oled.h        # Monochrome SSD1306 I2C HUD telemetry engine
│   ├── game_engine.h         # Abstract virtual Game interface & master state machine
│   ├── game_tetris.h         # 10x16 Grid Tetris gameplay implementation
│   ├── game_dino.h           # Side-scrolling endless running Dino hurdle game
│   ├── highscore.h           # LittleFS persistent JSON leaderboard serialization & vault
│   ├── sensors.h             # DHT11 + BMP180 true hardware RNG entropy hasher & easter egg engine
│   ├── sprites.h             # Shared pixel art assets & menu vector layouts
│   └── web_dashboard.h       # Non-blocking Async HTTP Server for network score reporting
├── src/
│   └── main.cpp              # System initialization, WiFi fail-safe management, & primary loop loopback
└── data/
    └── index.html            # Dark-mode arcade high-score leaderboard web UI formatted for smartphones/PCs
```
