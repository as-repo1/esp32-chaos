# 🔄 System Pipelines & Real-Time Loop Dynamics — `chaos-arcade`

To maintain fluid retro gameplay animations on a microcontroller running an async web server, I2C telemetry polling, and dual SPI/I2C displays concurrently, `chaos-arcade` implements a strict **Time-Sliced Priority Pipeline**.

---

## ⏱️ 1. Main Execution Timeline & Scheduling Intervals

Instead of sequential blocking delays (`delay()`) or unthrottled frame hammering, the system schedules operations across asynchronous time buckets inside `loop()`:

```mermaid
gantt
    title Real-Time Microcontroller Execution Pipeline (per 100ms Window)
    dateFormat  X
    axisFormat %s ms
    
    section Input Deck
    Debounce Poll (every 5ms)     :0, 5
    Debounce Poll (every 5ms)     :33, 5
    Debounce Poll (every 5ms)     :66, 5
    
    section TFT Viewport (~30 FPS)
    Game Physics Tick (33ms)      :33, 10
    Game Physics Tick (66ms)      :66, 10
    Game Physics Tick (99ms)      :99, 10
    
    section OLED HUD (10 FPS)
    Telemetry & Score Refresh     :100, 15
    
    section Background
    Async TCP Web Server (WiFi)     :crit, active, 0, 100
```

### Scheduled Time Windows
1. **`GAME_TICK_MS` (`33ms` / ~30 FPS Target)**:
   - Evaluates active game physical logic (Tetromino step descents, collision intersection boxes, Dino jumping gravity velocity).
   - Issues direct SPI commands over custom hardware pins (`GPIO 13/14/15/16`) to push pixel updates to the 1.8" TFT viewport.
2. **`HUD_TICK_MS` (`100ms` / 10 FPS Target)**:
   - Formats character strings and updates the 0.96" SSD1306 OLED via shared I2C bus (`GPIO 21/22`).
   - Keeps secondary telemetry independent from critical primary game physics routines.
3. **Continuous Input Sampling (`every loop() pass`)**:
   - Evaluates switch states with a tight 20ms debounce algorithm to instantly catch taps before frame draws occur.

---

## 🖥️ 2. Dual Display Synchronization Pipeline

Because both display subsystems run on distinct communication busses (**SPI** for TFT, **I2C** for OLED), render calls can take place independently without creating contention:

```mermaid
flowchart TD
    MAIN["ESP32 loop() Cycle"] --> INPUT["InputManager::update()"]
    INPUT --> CHECK_TFT{"millis() - lastGameTick >= 33ms?"}
    
    CHECK_TFT -- Yes --> TICK_GAME["Engine::update(input)\nEngine::render()"]
    TICK_GAME --> SPI_TX["Hardware SPI Transmission\n(SCK=14, MOSI=13)"] --> TFT_SCREEN["1.8 TFT Display (~30 FPS)"]
    
    CHECK_TFT -- No / Done --> CHECK_OLED{"millis() - lastHUDTick >= 100ms?"}
    CHECK_OLED -- Yes --> TICK_OLED["Engine::renderHUD()"]
    TICK_OLED --> I2C_TX["I2C Wire Protocol Transmission\n(SDA=21, SCL=22, Addr 0x3C)"] --> OLED_SCREEN["0.96 OLED Display (10 FPS)"]
    
    CHECK_OLED -- No / Done --> NEXT["Return / Next Loop Cycle"]
```

---

## 💾 3. Persistent Data & Web Dashboard Synchronization

Whenever a game session ends with a "Game Over" event, the data storage and web API pipelines trigger in sequence:

```mermaid
sequenceDiagram
    participant GE as GameEngine (Main Thread)
    participant HM as HighscoreManager
    participant LFS as LittleFS (Flash Storage)
    participant WS as AsyncWebServer (WiFi)
    participant WEB as User Web Browser

    GE->>GE: Detects Game Over condition
    GE->>HM: submitScore("Tetris", newScore)
    HM->>HM: Compares against cached Highscore
    alt New Record Highscore Achieved!
        HM->>LFS: File::open("/highscores.json", "w")
        HM->>LFS: Serialize JSON ({"tetris": newScore, ...}) & Save
        HM->>GE: Return True (Play Celebratory HUD state)
    end

    opt User visits Web Dashboard via Wi-Fi
        WEB->>WS: HTTP GET http://<ESP32_IP>/api/scores
        WS->>HM: getScoresJson()
        HM->>WS: Returns cached JSON payload
        WS->>WEB: HTTP 200 OK (application/json)
        WEB->>WEB: Dynamic DOM render of leaderboard cards!
    end
```

### Resilience Against Wear
To prevent unnecessary flash memory wear, `HighscoreManager` holds active leaderboard records directly in standard RAM during active play. Writes to internal LittleFS Flash memory occur **exclusively** when a newly submitted score outperforms existing saved records!
