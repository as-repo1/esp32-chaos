# DeskHUD C3 — ESP32-C3 Mini PC Companion

A Wi-Fi + USB Serial OLED companion for Linux built for **ESP32-C3 Mini** + **128×64 I2C OLED (SSD1306 / SH1106)** + **Touch Module** + **1 Physical Button**.

## Default Wiring (`include/config.h`)
All pins can also be changed at runtime via the built-in Web Portal or Serial CLI (`PIN <sda> <scl> <touch> <btn> [0|1]`) — and the firmware automatically probes common C3 I2C pin pairs (`4/5`, `8/9`, `5/6`, `6/7`, `20/21`) if the OLED isn't found on the default pins.

| Signal | Default GPIO | Notes |
| :--- | :---: | :--- |
| OLED `SDA` | `GPIO 4` | I2C `0x3C` (auto-probes `0x3C` / `0x3D`) |
| OLED `SCL` | `GPIO 5` | 400 kHz I2C |
| Touch `SIG` | `GPIO 6` | TTP223 active-HIGH |
| Button | `GPIO 7` | Wired to `GND` (`INPUT_PULLUP`); onboard `BOOT` (`GPIO 9`) also works as fallback |

## Controls
- **Touch Tap:** Next page (smooth slide transition)
- **Touch Double-Tap:** Toggle Screensaver / HUD
- **Touch Hold (0.6s):** Open **Page Jump Dock** (or **Pet** the Cyber-Cat in Screensaver!)
- **Button Click:** Context action — Play/Pause, Toggle Vitals/Top-Procs, Dismiss Notification, Start/Pause Pomodoro, Execute Quick Action, or Cycle Screensaver Mode
- **Button Double-Click:** Next Track, Next Notification, Reset/Toggle Pomodoro Mode, Next Action
- **Button Long-Press (0.8s):** Global **Mic Mute** toggle from any screen

## Screensaver Modes (6)
1. **Cyber-Cat / Bongo Buddy** (headbangs & wears headphones to live music, sweats at ≥80°C, sleeps when idle, purrs on touch)
2. **3D Polyhedron + Starfield** (bass-pulsing rotating cube + octahedron)
3. **Synthwave Horizon Grid** (retro striped sun + perspective floor + audio mountains)
4. **Interactive Particle Boids** (touch to burst/ripple)
5. **Minimalist Big Clock + Audio Horizon**
6. **Matrix Digital Rain + Notification Glitch**

## Build & Run
```bash
# 1. Flash firmware
cd /home/chaos/coding/esp32/s3/c3_deskhud
pio run -t upload

# 2. Run Linux companion daemon (auto-connects over USB Serial and/or Wi-Fi UDP)
python3 daemon/deskhud_daemon.py
```

### Setting Wi-Fi (Optional — USB Serial works immediately)
- Over Serial (`115200` baud): send `WIFI YourSSID YourPassword`
- Or connect to the `DeskHUD-C3-Setup` Wi-Fi AP and open `http://192.168.4.1` (once on Wi-Fi, open `http://deskhud.local`).
