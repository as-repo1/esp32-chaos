# 🎮 Chaos Arcade Station — Complete Instruction Manual

Welcome to your **Chaos Arcade Station**! This instruction manual provides everything you need to operate, play, and get the most out of your dual-display ESP32 retro gaming rig.

---

## ⚡ 1. Getting Started & Power Up

1. **Power Connection**: Plug a standard USB cable (Type-C or Micro-USB depending on your board revision) into the ESP32 port connected to your workstation PC or a reliable 5V USB power adapter.
2. **Boot Sequence**:
   - Within 2 seconds of initialization, the **1.8" Color TFT Screen** lights up and performs a rapid visual test, drawing the neon cyan & magenta **CHAOS ARCADE** startup banner.
   - The **0.96" Monochrome OLED Monitor** underneath triggers simultaneously, initiating ambient climate sensor reads (temperature/pressure) to seed the hardware randomization engine.
   - Once Wi-Fi initializes (connecting either to your preset local network or entering fallback AP mode), both screens transition directly into the **Arcade Menu**.

---

## 🖥️ 2. Understanding Your Dual Displays

```
+-----------------------------------+
|     1.8" COLOR TFT LCD SCREEN     |  <-- PRIMARY GAMEPORT
|     - Renders 30 FPS Gameplay     |      - Block Puzzles
|     - Vibrant Retro Themes        |      - High-Speed Jumpers
+-----------------------------------+
+-----------------------------------+
|      0.96" MONO OLED MONITOR      |  <-- TELEMETRY & HUD
|     - Displays Current Highscores |      - Level & Stats
|     - Shows Network IP & Climate  |      - Live System Health
+-----------------------------------+
```

Your arcade companion divides screen responsibilities so gaming action never stutters:
- **Top Display (Color TFT)**: Your primary visual viewport for playing games, navigating menus, and watching game animations.
- **Bottom Display (Monochrome OLED)**: Your real-time tactical dashboard. During gaming sessions, it displays your ongoing level progression, multiplier rates, and target record high score.

---

## 🕹️ 3. The Dual-Switch Control Scheme

The console is engineered for rapid response times using two low-latency mechanical keyboard switches. Instead of relying on complex multiline joysticks, every game mode takes full advantage of smart timing gestures!

```
     [ LEFT SWITCH (Key 1) ]          [ RIGHT SWITCH (Key 2) ]
     Wired straight to GPIO 25        Wired straight to GPIO 26
```

### 🧭 Main Launcher Menu Controls
When sitting at the main selection menu:
- **Tap Left Switch**: Shifts selection arrow DOWN to the next available game title.
- **Tap Right Switch**: Shifts selection arrow UP to the previous game title.
- **Press BOTH Switches Simultaneously (Combo)**: Launches the currently selected game immediately!

---

## 🧱 4. GAME GUIDE #1: TETRIS (Block Builder)

```
+----------+ 
|          |    <-- Falling Tetromino Block
|   [][]   |    
|   [][]   |    <-- Goal: Assemble clean horizontal rows
|          |        across the 10x16 playing board!
|[]  [][][]|    
+----------+
```

### Objective
Guide random puzzle shapes down onto the playing board. Complete seamless horizontal lines across the entire 10-block width to clear them and score big points. As you clear rows, your Level increases and pieces descend faster!

### Tetris Controls
| Action | Gesture Required | Pro-Tip / Technique |
| :--- | :--- | :--- |
| **Move Left** | **Quick Tap Left Switch** | Tap repeatedly to nudge a shape leftward block-by-block. |
| **Move Right** | **Quick Tap Right Switch** | Tap repeatedly to shift rightward toward wall boundaries. |
| **Rotate Piece** | **Hold Left Switch** (for >150ms) | Smoothly flips your active Tetromino 90 degrees clockwise! |
| **Soft Drop** | **Hold Right Switch** (for >150ms) | Accelerates descent speeds to lock pieces into place instantly! |
| **Pause Game** | **Press BOTH Switches** | Freezes piece physics and opens the pause menu screen. |

### Scoring & Progression
- **Point Calculation**: $\text{Score Earned} = \text{Lines Cleared} \times 100 \times \text{Current Level}$
- **Level Increments**: Your difficulty tier levels up automatically after every **5 successful row clears**!

---

## 🦖 5. GAME GUIDE #2: DINO RUN (Endless Desert Race)

```
       [ SUN / EASTER EGG ICON ]
       
              [ DINO ]
                /_\    
  ______________\|/______[_]____[__]_______
                       ^ Incoming Cactus Obstacles!
```

### Objective
Help your pixelated runner sprint across an endless desert highway without tripping over incoming spiked cacti or flying hazard barriers! Speed escalates steadily over time!

### Dino Controls
| Action | Gesture Required | Pro-Tip / Technique |
| :--- | :--- | :--- |
| **Jump** | **Quick Tap Right Switch** | Leaps into the air over low and medium terrain cactus patches. |
| **Duck / Fast-Fall** | **Quick Tap Left Switch** | While on the ground, ducks underneath overhead obstacles. When tapped **mid-air**, instantly pulls your runner back to earth to avoid hitting upcoming high hazards! |
| **Pause Game** | **Press BOTH Switches** | Suspends current running velocity and opens the pause screen. |

---

## 🌟 6. Hidden Environmental Easter Eggs

Because your arcade console actively monitors real room temperature via its onboard **DHT11 sensor** and atmospheric pressure via its **BMP180 module**, your ambient room climate physically changes the game world!

- ☀️ **The Heat Wave Warning (Scorching Sun)**:
  - **Activation Condition**: Room Temperature surpasses **32°C (89.6°F)**.
  - **In-Game Effect**: An aggressive glowing orange-red desert sun rises in the background sky of **Dino Run**, signifying extreme environmental conditions!
- ❄️ **Frost Freeze Theme**:
  - **Activation Condition**: Room Temperature drops below **10°C (50.0°F)**.
  - **In-Game Effect**: Transmute menu accents and display borders from vibrant cyan into freezing icy whites and pale cool blue tones!

---

## 🌐 7. Wireless Web Leaderboard & High-Score Storage

Every time you hit a Game Over, the onboard `HighscoreManager` evaluates your score. If you achieved a new personal record, the firmware saves it into persistent **LittleFS flash memory**—meaning your achievements survive reboots and power outages!

### How to Check Leaderboards on your Smartphone / Computer:
1. **Connect to Wi-Fi**: Make sure your phone or laptop is connected to the same wireless network as your desk workstation (default network configured in `config.h`, e.g., `Airtel_a204`).
2. **Locate IP Address**: Look at the bottom **OLED Display Monitor** during system boot or while waiting at the main menu. It clearly prints the assigned network IP address (for example: `192.168.1.45`).
3. **Open Browser**: Launch Chrome, Safari, or Firefox on your computer or smartphone and enter the IP address directly into the URL address bar:
   ```http
   http://192.168.1.45
   ```
4. **View Records**: Marvel at your high-score cards, view real-time game logs, and track your all-time Tetris line clears!

---

## 🛠️ 8. Troubleshooting & Quick Solutions

| Symptom / Behavior | Possible Cause | Solution |
| :--- | :--- | :--- |
| **TFT Screen stays solid white** | Display failed to initialize over custom hardware SPI pins. | Ensure you flashed the latest firmware utilizing custom `TFT_MOSI_PIN (GPIO 13)` and `TFT_SCLK_PIN (GPIO 14)`. Re-upload via `pio run -t upload`. |
| **Web dashboard fails to load (`404`)** | LittleFS filesystem image was never uploaded to flash storage. | Run `pio run -t uploadfs` in terminal to write `data/index.html` to internal flash memory. |
| **Switch feels unresponsive or repeating** | Mechanical contact bounce or loose jumper wire. | Confirm switches tie directly from **GPIO 25/26** to **GND**. Our internal firmware debounce routine automatically scrubs noise down to 20ms intervals. |
| **Scores reset after power cycling** | Corrupted JSON formatting in flash memory. | Power cycle device holding down both switches, or simply beat the default score of 0 once to re-serialize clean JSON storage! |

---

*Enjoy your high-speed retro gaming sessions on Chaos Arcade!*
