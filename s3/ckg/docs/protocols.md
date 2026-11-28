# Communication & Signal Protocols Specification

This document formally specifies all wire-level, network, and hardware protocols implemented across the ecosystem.

---

## 1. WS2812B 800 kHz Single-Wire NRZ Protocol

WS2812B addressable LEDs use a single data wire with Non-Return-to-Zero (NRZ) pulse-width modulation at a nominal frequency of 800 kHz ($1.25\,\mu\text{s}$ per bit).

### Pulse Timing Requirements

| Parameter | Description | Typical Value | Allowed Tolerance |
|---|---|---|---|
| **$T_{0H}$** | Bit '0' code, high-level time | $350\,\text{ns}$ | $\pm 150\,\text{ns}$ |
| **$T_{0L}$** | Bit '0' code, low-level time | $800\,\text{ns}$ | $\pm 150\,\text{ns}$ |
| **$T_{1H}$** | Bit '1' code, high-level time | $700\,\text{ns}$ | $\pm 150\,\text{ns}$ |
| **$T_{1L}$** | Bit '1' code, low-level time | $600\,\text{ns}$ | $\pm 150\,\text{ns}$ |
| **$T_{RES}$** | Latch / Reset code, low-level time | $> 50\,\mu\text{s}$ (or $> 280\,\mu\text{s}$ for V5) | Min |

```
Bit '0': ───┐               (350ns High, 800ns Low)
            └───────────────
Bit '1': ──────┐            (700ns High, 600ns Low)
               └────────────
Reset:   ─────────────────── (> 50µs Low)
```

### Frame Composition
Each pixel requires **24 bits** in **GRB** order (Green MSB first, then Red, then Blue):
$$\text{Pixel Frame} = G_7 G_6 G_5 G_4 G_3 G_2 G_1 G_0 \; R_7 R_6 R_5 R_4 R_3 R_2 R_1 R_0 \; B_7 B_6 B_5 B_4 B_3 B_2 B_1 B_0$$
For 59 LEDs:
$$59 \times 24\,\text{bits} = 1416\,\text{bits} \implies 1416 \times 1.25\,\mu\text{s} = 1.77\,\text{ms} + 50\,\mu\text{s} \text{ Reset} \approx 1.82\,\text{ms total frame time}$$
This yields a theoretical hardware throughput ceiling of $>500\,\text{FPS}$.

---

## 2. High-Throughput WebSocket Frame Protocol (Port 81)

Real-time cinema ambilight frames bypass HTTP overhead and are pushed directly to the ESP32-S3 over WebSockets on port 81.

### Segment Individual LED Payload (`seg.i`)
To minimize transmission payload size, frames are serialized as compact arrays containing sequential index and 6-character hex strings:

```json
{
  "seg": {
    "i": [
      0, "1A2B3C",
      1, "1A2B3D",
      2, "1F2E3A",
      ...,
      58, "0A0F12"
    ]
  }
}
```

### Parsing Mechanics (`esp32_wled_lite.ino`)
When a WebSocket text packet is received:
1. `ArduinoJson` inspects for the `"seg"` key and `"i"` array.
2. Iterates over elements in steps of 2:
   - `index = doc["seg"]["i"][k].as<int>()`
   - `hexColor = doc["seg"]["i"][k + 1].as<const char*>()`
3. Decodes hex characters into 24-bit RGB integer and calls `strip.setPixelColor(index, r, g, b)`.
4. Executes `strip.show()` only once per complete payload.
5. Limits execution to $\le 60\,\text{FPS}$ to guarantee buffer health.

---

## 3. WLED Standard JSON REST API (Port 80)

The ESP32-S3 exposes a compatible subset of the industry-standard WLED JSON API.

### `GET /json/state`
Returns the current device state:
```json
{
  "on": true,
  "bri": 128,
  "transition": 7,
  "ps": -1,
  "bss": 0,
  "freeheap": 182400,
  "seg": [
    {
      "id": 0,
      "start": 0,
      "stop": 59,
      "len": 59,
      "col": [[255, 160, 0], [0, 0, 0], [0, 0, 0]],
      "fx": 0,
      "sx": 128,
      "ix": 128
    }
  ]
}
```

### `POST /json/state`
Mutates lighting state with partial or complete payloads:
```json
{
  "on": true,
  "bri": 200,
  "seg": {
    "col": [[0, 255, 128]]
  }
}
```

### `GET /json/info`
Returns device metadata, architecture, and network parameters:
```json
{
  "ver": "0.14.0-chaos",
  "name": "Chaos-ESP32-Light",
  "leds": {
    "count": 59,
    "fps": 60,
    "maxpwr": 3500,
    "maxseg": 1
  },
  "ip": "10.142.252.233",
  "mac": "98:c3:77:b4:83:e0",
  "arch": "esp32s3",
  "core": "v2.0.14"
}
```

---

## 4. I2C Fast-Mode OLED Protocol (GPIO 8 / GPIO 6)

- **Standard**: I2C Fast-mode @ 400 kHz (`Wire.setClock(400000)`).
- **Target Address**: `0x3C` (SH1106 / SSD1306 controller).
- **Transmission Frame**:
  - Control byte `0x00`: Command stream (Page address, column address, display on/off, contrast).
  - Control byte `0x40`: Display Data RAM stream (128 columns $\times$ 8 pages = 1024 bytes per complete frame buffer).
- **Throttling Policy**: During live WebSocket streaming, I2C transmissions are throttled to a maximum rate of 5 Hz (200 ms interval) to prioritize the WS2812B RMT channel.

---

## 5. Media HUD & BLE HOGP Protocols

### 64×64 Maximized Monochrome Album Art Upload (`POST /art`)
- **Format**: Plain text HTTP POST containing a 1024-character hexadecimal string representing 512 bytes of 1-bit XBM image data (or legacy 576-character for 48×48).
- **Dimensions**: 64 columns $\times$ 64 rows (renders from $(0,0)$ to $(63,63)$ with zero padding on top, left, and down sides).
- **Row Mapping**: Each row spans 8 bytes ($\lceil 64 / 8 \rceil = 8$ bytes), LSB first.
- **Bit Interpretation**: Binary `1` turns on the OLED pixel (White); `0` leaves it off (Black).
- **Endpoint Response**: `200 OK {"status":"ok","size":"64x64"}`.

### Media Metadata Protocol (`GET/POST /media`)
Transmits playback state, app identifier, and timing metrics:
```
http://<esp32-ip>/media?app=youtube&title=Song+Name&artist=Artist+Name&pos=45&dur=210&status=playing
```

### Bluetooth Low Energy HOGP (HID Over GATT Profile)
- **Device Service**: Human Interface Device Service (`0x1812`).
- **Media Keys Report ID**: `MEDIA_KEYS_ID (0x02)`.
- **Characteristic UUID**: `0x2A4D` (Input Report with Client Characteristic Configuration Descriptor `0x2902`).
- **Keycodes Supported**:
  - `KEY_MEDIA_VOLUME_UP` (`0x00E9`)
  - `KEY_MEDIA_VOLUME_DOWN` (`0x00EA`)
  - `KEY_MEDIA_PLAY_PAUSE` (`0x00CD`)
  - `KEY_MEDIA_NEXT_TRACK` (`0x00B5`)
- **Pacing Standard**: 12 ms keydown hold time, followed by 12 ms release hold time, capped at 2 steps per superloop iteration to prevent ATT packet buffer overflow.

---

## 6. OLED Display Studio REST Protocol (`GET/POST /oled`)

The `/oled` endpoint provides bi-directional synchronization between the physical OLED screen and the web studio:

- **Endpoint**: `http://<esp32-ip>/oled`
- **Supported Methods**: `GET`, `POST` (JSON body or URL query parameters)
- **JSON Payload Format**:
```json
{
  "mode": 0,
  "artPos": 0,
  "vis": 0,
  "icon": true,
  "prog": true,
  "div": true,
  "bri": 255,
  "inv": false,
  "flip": false,
  "pwr": true,
  "auto": false,
  "text": "LumiOS Smart Desk"
}
```

### Parameter Specification
- `mode`: `0` = Music HUD, `1` = Clock & Telemetry, `2` = 128px Spectrum, `3` = Ambient Mirror, `4` = Custom Banner.
- `artPos`: `0` = Left (Maximized 64×64), `1` = Right, `2` = Hidden (Full Width 128px).
- `vis`: `0` = Equalizer Bars, `1` = Sine Waveform, `2` = Floating Peak Dots, `3` = Disabled.
- `icon`, `prog`, `div`: Boolean flags controlling visibility of app badge, duration progress bar, and center divider.
- `bri`: 8-bit contrast byte (`0`–`255`), mapped directly to SH1106 contrast register.
- `inv`: Invert display command (`0xA7` Invert / `0xA6` Normal).
- `flip`: Rotation control (`U8G2_R2` 180° / `U8G2_R0` 0°).
- `pwr`: Power save toggle (`u8g2.setPowerSave(pwr ? 0 : 1)`).
- `auto`: Smart media auto-switching between Music HUD and Clock Telemetry based on `media_playing`.
- `text`: String payload for Mode 4 marquee ticker.
