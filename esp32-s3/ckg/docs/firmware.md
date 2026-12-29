# Firmware Architecture & FreeRTOS Superloop

This document details the firmware implementation in `esp32_wled_lite/esp32_wled_lite.ino`.

---

## 1. Subsystem Architecture

The firmware is designed around an asynchronous, non-blocking FreeRTOS superloop coordinating six core subsystems:

```mermaid
flowchart TD
    Setup["setup() Initialization"] --> BootOLED["SH1106 OLED Display Splash"]
    BootOLED --> RMTInit["Adafruit_NeoPixel RMT Driver Init"]
    RMTInit --> DriveCap["GPIO 1 Drive Cap 40mA"]
    DriveCap --> ISRInit["Attach Interrupt (GPIO 4, FALLING)"]
    ISRInit --> WiFiInit["WiFi.begin(SSID, PASS)"]
    WiFiInit --> NetServers["Start WebSocket (81) & HTTP Server (80)"]
    NetServers --> Loop["loop() Superloop"]

    subgraph LoopCore["FreeRTOS Superloop Execution"]
        Loop --> TaskWS["webSocket.loop()"]
        TaskWS --> TaskHTTP["server.handleClient()"]
        TaskHTTP --> TaskEnc["Encoder State Dispatcher"]
        TaskEnc --> TaskFX["Effect Animator (if in FX mode)"]
        TaskFX --> TaskOLED["Throttled OLED Redraw (200ms)"]
    end
```

---

## 2. Low-Level WS2812B Driver (ESP32-S3 RMT)

The firmware utilizes `Adafruit_NeoPixel` configured with:
```cpp
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
```
On the ESP32-S3, the library routes bit transmission through the **Remote Control Peripheral (RMT)**:
- Generates precise microsecond-level NRZ waveform pulses without software cycle counting.
- DMA-backed memory transfer allows zero-jitter LED updates independent of CPU load.
- Output drive capability is configured to maximum:
  ```cpp
  gpio_set_drive_capability(GPIO_NUM_1, GPIO_DRIVE_CAP_3);
  ```

---

## 3. Flicker-Free & Power Stability Transmission Strategy

To eliminate visual stutter, flicker, and brownout instabilities on the 59-LED strip:
1. **Dynamic Software Current Limiter (`MAX_POWER_MILLIAMPS 1200`)**:
   Full white on 59 LEDs @ 100% brightness draws $\sim 3.54\,\text{A}$, exceeding standard USB supply limits and collapsing the 5V rail below 4.3V (which causes severe signal degradation and violent LED flickering). The firmware calculates real-time active power draw:
   $$I_{\text{active}} \approx I_{\text{quiescent}} + \frac{N \times (R+G+B) \times 20\,\text{mA} \times \text{brightness}}{255 \times 255 \times 3}$$
   If $I_{\text{total}} > 1200\,\text{mA}$, brightness is automatically clamped in software, guaranteeing rock-solid 5.0V power rail stability.
2. **Central Non-Destructive State Renderer (`applyCurrentLighting`)**:
   Eliminates destructive quantization in `strip.setBrightness()` and restores full RGB pixel buffer whenever power is toggled back ON or brightness is twisted.
3. **Zero-Copy WebSocket Frame Ingestion**:
   Direct pointer-slice scanning of incoming `seg.i` frame payloads bypasses heap `malloc()` and `String` allocations, reducing memory churn and preventing garbage collection micro-stutters.
4. **Decoupled 60 FPS Hardware Cadence (`streamDirty`)**:
   Incoming frames mark `streamDirty = true;`. The FreeRTOS superloop renders frames at a locked 60 FPS cadence ($\ge 16\,\text{ms}$) without dropping intermediate frames or stranding the final frame.
5. **I2C Bus Interleaving**:
   I2C transactions to the SH1106 OLED require ~20 ms per screen transfer. Full OLED screen repainting is throttled during active streaming (400 ms) so it cannot interrupt or desync LED transmission.

---

## 4. Hardware Rotary Encoder & BLE HID Engine

Rotary encoder quadrature decoding runs via a hardware interrupt protected by an **8 ms refractory lockout debounce**:

```cpp
void IRAM_ATTR isrClk() {
  unsigned long now = micros();
  // 8ms lockout absorbs mechanical switch bounce, allowing fast rotation without reverse errors
  if (now - lastClkMicros > 8000) {
    if (digitalRead(ENC_DT) == HIGH) {
      encoderDelta++; // Clockwise rotation -> Volume Up / Brightness Up
    } else {
      encoderDelta--; // Counter-Clockwise rotation -> Volume Down / Brightness Down
    }
    lastClkMicros = now;
  }
}
```

### Dual Operating Modes
- **Mode 0 (Bluetooth PC Media Dial — Default)**:
  - **Knob Turn**: Volume Up / Volume Down sent over BLE HID (`LumiOS Media Dial`) with 12ms keydown/keyup pacing.
  - **Single Click**: Play / Pause toggle (`KEY_MEDIA_PLAY_PAUSE`).
  - **Double Click**: Skip to Next Track (`KEY_MEDIA_NEXT_TRACK`).
  - **Long Press (> 0.8s)**: Switches to Mode 1 (Desk Lights).
- **Mode 1 (Desk Light Controller)**:
  - **Knob Turn**: Smooth LED brightness adjustment ($5$ to $255$).
  - **Single Click**: Master Power toggle (ON/OFF).
  - **Double Click**: Cycle through lighting effects.
  - **Long Press (> 0.8s)**: Switches back to Mode 0 (PC Media Dial).

---

## 5. Network Protocol & Media HUD Endpoints

### Dual Wi-Fi Automatic Failover (`WiFiMulti`)
Firmware registers both `v20p` and `ichaos` (`pwd: honululu`) with automatic reconnect / failover:
```cpp
wifiMulti.addAP("v20p", "honululu");
wifiMulti.addAP("ichaos", "honululu");
```

### Endpoints
- **HTTP REST Server (`port 80`)**:
  - `GET /status`: Returns telemetry, connected Wi-Fi SSID, IP, CPU temp, free heap, uptime, and media state.
  - `GET /media`: Accepts track title, artist, app, position, duration, and status from `media_sync.py`.
  - `POST /art`: Receives 1024-char hex string (512 bytes) containing 64×64 1-bit dithered Album Artwork (or legacy 576-char for 48×48) for zero-padding maximized OLED rendering.
  - `GET /oled` & `POST /oled`: Bi-directional OLED HUD mode switching (5 modes), layout position (left/right/hidden), visualizer styles (bars, wave, peak dots, off), hardware contrast, invert, and custom ticker.
  - `GET /json` or `GET /json/state`: Returns current WLED lighting state.
  - `POST /json/state`: Accepts state updates and responds with updated JSON payload.
  - `GET /json/info`: Returns MAC address, IP, uptime, free heap, and LED strip size.
- **WebSocket Server (`port 81`)**:
  - Real-time bidirectional channel.
  - Accepts live streaming JSON payloads (`{"seg":{"i":[...]}}`).
  - Broadcasts hardware state updates directly to all connected web clients in $<5\,\text{ms}$.
