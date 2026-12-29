# 📖 Operational Workthrough & Game Guide — `chaos-arcade`

Welcome to the player manual and walkthrough guide for **`chaos-arcade`**! This document explains how to operate the workstation, select games, master the two-button control scheme, check high scores, and discover hidden environmental easter eggs.

---

## 🧭 1. Navigating the Arcade Launcher (Menu Mode)

When your ESP32 boots up, both screens animate to life and display the central arcade menu:
- **TFT Screen (Primary)**: Displays a cyan & magenta neon **CHAOS ARCADE** title header, along with a highlighted game selection list (e.g., `> TETRIS`, `  DINO RUN`).
- **OLED HUD (Secondary)**: Broadcasts your connection status, assigned local IP address, and prompt instructions to start.

### Menu Control Scheme
| Action | Switch Input | Function |
| :--- | :---: | :--- |
| **Cycle Next Game** | **Tap Left Switch** | Shifts the cursor arrow (`>`) down through the available game titles. |
| **Cycle Previous** | **Tap Right Switch** | Shifts the cursor arrow (`>`) upward in the list. |
| **Launch Game** | **Press BOTH Switches (Combo)** | Confirms selection, clears screens, and immediately starts gameplay! |

---

## 🧱 2. TETRIS — Two-Button Mastery Guide

Our lightweight embedded Tetris engine packs traditional falling-block puzzles into a streamlined dual-button input design!

### Gameplay Objective
Stack falling shapes (tetrominos) onto the 10×16 playing matrix. Fill horizontal lines entirely across to clear rows, boost your score multiplier, and advance to higher speeds!

```
+----------+ 
|          |    <-- Piece falls automatically
|   [][]   |    <-- Tap Left/Right to shift X position
|   [][]   |    <-- Hold Left to ROTATE piece!
|          |    <-- Hold Right for high-speed SOFT-DROP!
|[]  [][][]|    <-- Complete rows to earn points!
+----------+
```

### Tetris Controls
- **Move Left**: **Tap Left Switch** once quickly.
- **Move Right**: **Tap Right Switch** once quickly.
- **Rotate Piece (90° Clockwise)**: **Press & Hold Left Switch** (~150ms).
- **Soft Drop (Fast Fall)**: **Press & Hold Right Switch** (~150ms) to accelerate block down to stack floor.
- **Pause Game**: **Press BOTH Switches Simultaneously (Combo)**.

### Scoring & Level Acceleration
- Every cleared line earns base points scaled by current speed level: $\text{Score} = \text{Lines Cleared} \times 100 \times \text{Level}$.
- Every **5 line clears**, your Level increments by +1, automatically increasing piece fall speeds!

---

## 🦖 3. DINO RUN — Desert Survival Guide

Inspired by offline browser jumpers, **Dino Run** places you in an endless desert side-scrolling obstacle race where reflexes determine success!

### Gameplay Objective
Navigate your running pixel Dinosaur across an infinitely scrolling desert floor. Jump over prickly cactus patches while avoiding collisions!

### Dino Controls
- **Jump**: **Tap Right Switch** (Leaps over approaching cacti; jump height matches standard physics velocity trajectories).
- **Duck / Mid-Air Fast Drop**: **Tap Left Switch** while running to duck, or press while airborne to instantly force a rapid ground descent and evade overhead hazards!
- **Pause Game**: **Press BOTH Switches Simultaneously (Combo)**.

---

## 🌟 4. Environmental Easter Eggs

Because **chaos-arcade** reads genuine ambient room climate telemetry on boot via its DHT11 temperature and BMP180 atmospheric sensors, the gameplay world actively reflects your physical workstation conditions!

- ☀️ **Heat Wave Mode (`isHeatWave()`)**:
  - **Condition**: Ambient Room Temperature exceeds **32.0°C** (89.6°F).
  - **Effect**: During a game of **Dino Run**, an intense red scorching desert sun symbol automatically rises over the TFT skyline, symbolizing high ambient temperatures!

- ❄️ **Freezing Condition (`isFreezing()`)**:
  - **Condition**: Ambient Room Temperature drops below **10.0°C** (50.0°F).
  - **Effect**: Shifts standard menu headers and borders into icy white & cool cyan ice themes!

---

## 🏆 5. Checking High Scores on the Web Dashboard

Your top scores in both **Tetris** and **Dino Run** are never lost—whenever a game ends, `HighscoreManager` automatically writes personal records to persistent ESP32 LittleFS flash storage.

To inspect high scores from your PC or smartphone:
1. Ensure your device is on the same Wi-Fi network as the board (`Airtel_a204` or the backup AP `ChaosArcade-AP`).
2. Glance at the OLED HUD on boot to verify your device's network IP address (e.g., `http://192.168.1.50`).
3. Open your favorite web browser and navigate to that IP address to view the neon green **Chaos Arcade High-Score Dashboard**!
