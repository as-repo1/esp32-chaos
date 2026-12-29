# Web Studio Architecture (chaos-esp32-light)

This document describes the modern web control center and cinema ambilight engine built with React 18, Vite, and Tailwind CSS in `chaos-esp32-light`.

---

## 1. Application Architecture

```mermaid
flowchart TD
    Browser["Chromium Browser Window"] --> SecureCtx["window.isSecureContext Verification"]
    SecureCtx --> App["React 18 App Root (App.jsx)"]

    subgraph StateManagement["Client State & Connectivity"]
        App --> WledContext["WledContext (Context API)"]
        WledContext --> HTTPBridge["HTTP REST Poller (port 80)"]
        WledContext --> WSSocket["WebSocket Bridge (port 81)"]
    end

    subgraph StudioEngines["Studio Engines"]
        App --> AmbilightEngine["Ambilight Cinema Engine (AmbilightView.jsx)"]
        App --> MusicEngine["Music Reactive Engine (AudioContext FFT)"]
        App --> LightingStudio["Lighting Studio & Palette Picker"]
        App --> MultiDevice["Multi-Device Synchronizer"]
    end

    subgraph MediaPipeline["Media Capture Pipeline"]
        AmbilightEngine --> ScreenCapture["navigator.mediaDevices.getDisplayMedia()"]
        ScreenCapture --> HiddenCanvas["Off-Screen 2D Downsample Canvas"]
        HiddenCanvas --> EdgeAnalyzer["Perimeter Edge Sampler (Top/Right/Bottom/Left)"]
        EdgeAnalyzer --> FormatPacket["Packetizer: {'seg':{'i':[...]}}"]
        FormatPacket --> WSSocket
    end
```

---

## 2. Secure Context & Chromium Media Capture

### Origin Normalization
Under modern Chromium security policies, `navigator.mediaDevices.getDisplayMedia` is strictly blocked in unauthenticated, non-secure origins.
- `http://0.0.0.0:8080` is treated as **insecure**, causing `Cannot read properties of undefined (reading 'getUserMedia')` or immediate permission rejection.
- `http://localhost:8080` and `http://127.0.0.1:8080` are recognized as **Secure Contexts** (`window.isSecureContext === true`).
- `chaos-esp32-light/index.html` contains automated origin normalization:
```javascript
if (window.location.hostname === "0.0.0.0") {
  window.location.replace(window.location.href.replace("0.0.0.0", "localhost"));
}
```

---

## 3. Real-Time Cinema Ambilight Engine

### Pipeline Mechanics
1. **Screen Capture Stream**: User selects any monitor, window, or Chrome tab playing video (e.g. YouTube, Netflix, VLC).
2. **Off-Screen Downsampling**: A hidden `<canvas>` captures frames at 30–60 FPS.
3. **Perimeter Edge Partitioning**:
   The canvas is subdivided into four perimeter sampling zones corresponding to the TV / monitor borders:
   - **Top Edge**: 21 LEDs
   - **Right Edge**: 9 LEDs
   - **Bottom Edge**: 21 LEDs
   - **Left Edge**: 9 LEDs
   Total = 60 (or 59 mapped physically) LEDs.
4. **Ordering & Wiring Presets**:
   Supports customizable physical wiring topologies:
   - `Bottom-Left -> Top -> Right -> Bottom`
   - `Top -> Right -> Bottom -> Left (Clockwise)`
   - `Bottom -> Right -> Top -> Left`
5. **Color Averaging & Saturation Boost**:
   Pixel samples in each boundary zone are averaged and run through an optional saturation multiplier to produce vibrant background glow on the wall.
6. **Hardware Dispatch**:
   Assembled into compact `seg.i` arrays and transmitted across the WebSocket connection in $<15\,\text{ms}$.

---

## 4. Web Audio Reactive Engine

- Uses `AudioContext` and `AnalyserNode` with Fast Fourier Transform (FFT) size 256.
- Frequency bins are grouped into:
  - **Bass (20–150 Hz)**: Drives master pulse, beat detection, and strobe.
  - **Mids (150–2000 Hz)**: Drives color shift along the strip length.
  - **Highs (2000–12000 Hz)**: Drives sparkle and perimeter chase effects.

---

## 5. MPRIS Companion Daemons

### A. Media Sync & Album Art HUD Daemon (`media_sync.py`)
A continuous background daemon tracking active desktop media players via MPRIS/`playerctl` (Spotify, YouTube, Zen, VLC, Apple Music):
- **Dynamic IP Auto-Discovery**: Probes cached IP, mDNS hostname (`http://esp32-light.local`), known static subnets (`172.20.10.x`, `10.142.252.x`), and reconnects automatically across Wi-Fi networks.
- **Metadata Sync**: Polls playback status, artist, track title, album, duration, and position, streaming to `POST http://<IP>/media`.
- **64×64 Maximized Album Art Pipeline**:
  1. Detects `mpris:artUrl` changes or local image files.
  2. Downloads / reads image data.
  3. Center-crops to 1:1 aspect ratio.
  4. Resizes to 64×64 pixels using high-quality Lanczos resampling.
  5. Dithers to 1-bit monochrome bitmap via Floyd-Steinberg dithering.
  6. Encodes bitmap as a 1024-character hex string (512 bytes row-major XBM format).
  7. Uploads via `POST http://<IP>/art` to render on the OLED display with zero padding on top, left, and down sides.

### B. Lighting Color Extraction Daemon (`chaos_mpris_companion.py`)
A background Linux service monitoring media players over D-Bus (`org.mpris.MediaPlayer2`):
- Reads active playback status (`Playing`, `Paused`, `Stopped`).
- Extracts album artwork, computes dominant vibrant palette colors using k-means, and automatically synchronizes the ESP32-S3 lighting strip via WebSocket.

---

## VI. OLED Display Studio Tab

The web portal includes an interactive **OLED Display Studio** featuring a live virtual 128×64 canvas emulator:

1. **Display Modes (What to Show):**
   - **Mode 0 (Now Playing Music HUD):** Maximized 64×64 album art, marquee title, artist, progress bar, timestamps, and audio visualizer.
   - **Mode 1 (Digital Clock & Telemetry):** Retro 24h clock, Wi-Fi SSID & RSSI dBm signal meter, CPU temperature, free heap, uptime, and light state.
   - **Mode 2 (128px Audio Spectrum):** 32-band high-density graphic equalizer spanning all 128 pixels with floating peak hold dots and gravity physics.
   - **Mode 3 (Ambient Lightbar Mirror):** 59-LED virtual strip mirror, active effect name, RGB hex values, and brightness gauge.
   - **Mode 4 (Cyberpunk Banner Marquee):** Custom scrolling marquee ticker with user-defined headline text.

2. **Customization Controls (Where & How to Show):**
   - **Artwork Placement:** Left (Maximized 64×64), Right Side, or Hidden (Full Width 128px).
   - **Visualizer Style:** Equalizer Bars, Sine Waveform, Floating Peak Dots, or Disabled.
   - **Element Toggles:** App Icon (Spotify / YouTube), Track Duration Bar, Center Divider Line.
   - **Hardware Contrast & Inversion:** Contrast slider (0–255), Invert Colors (white theme), Flip 180° (inverted mounting), and Display Sleep/Wake.
   - **Smart Auto-Switching:** Automatically displays Music HUD during active playback, and transitions to Digital Clock & System Telemetry when paused.
   - **Real-Time Endpoint:** `GET /oled` and `POST /oled` communicate with the ESP32 firmware in real time.
