# API, Protocols & Developer Reference

Technical reference for **Chaos Light** REST HTTP endpoints, WLED compatibility, WebSocket binary streaming, UDP sync ports, BLE GATT characteristics, NVS persistence keys, and build pipeline.

---

## 1. HTTP REST API (Port `80`)

### Studio & Status Endpoints

| Method | Endpoint | Description |
|---|---|---|
| `GET` | `/` | Serves gzipped Web Studio SPA from `web_ui_gz[]` (`PROGMEM`) |
| `GET` | `/manifest.json` | PWA web app manifest (`Chaos Light`) |
| `GET` | `/api/status` | Full JSON device state, presets, zones, OLED settings, touch config, battery telemetry (`batOk`, `batPct`, `batMv`), Wi-Fi RSSI, heap, uptime |
| `GET` | `/api/set?...` | Update light state parameters (below) |
| `POST` | `/api/paint` | Comma-separated `RRGGBB` hex colors (`plain` body). Prefix `SAVE:` persists `paintBuf` to NVS |
| `GET` | `/api/zone?id=0..2&en=0\|1&r=&g=&b=` | Enable 3-zone mode and update Left (`0`), Center (`1`), or Right (`2`) zone |
| `GET` | `/api/preset?id=0..5[&act=save]` | Load preset `0..5` or save current state (`act=save`) |
| `GET` | `/api/timer?min=0..180` | Set sleep countdown timer (`0` cancels) |
| `GET` | `/api/pomo?en=0\|1` | Start (`1`, 25m focus / 5m break) or stop (`0`) Pomodoro mode |
| `GET` | `/api/auto?...` | Configure Sunrise (`srEn`, `srH`, `srM`, `srDur`) & Daily Schedule (`schEn`, `onH`, `onM`, `offH`, `offM`) |
| `GET` | `/api/oled?...` | Update OLED state (`page`, `wf`, `bf`, `as`, `mask`, `con`, `flip`, `inv`, `hdr`, `toast`, `react`, `cycle`, `saver`, `svrKind`) |
| `GET` | `/api/cfg?...` | Configure hardware (`count`, `pin`, `order`, `maxMa`, `inMode`, `btnPin`, `tEn`, `tPin`, `t1`, `t2`, `tl`, `proxEn`, `proxTarget`, `proxRssi`, `proxAway`, `tz`, `ssid`, `pass`) |
| `GET` | `/api/stream/stop` | Stop active UDP/WebSocket live frame stream and resume local effects |
| `GET` | `/api/test` | Run single-pixel white/blue diagnostic chase across `0..ledCount-1` |
| `GET` | `/api/reboot` | Return `{"ok":true}` and restart ESP32-C3 (`ESP.restart()`) |

#### `/api/set` Query Parameters
`on` (`0|1`), `bri` (`2..100`), `spd` (`5..100`), `int` (`5..100`), `fx` (`0..17`), `r`/`g`/`b` (`0..255`), `r2`/`g2`/`b2` (`0..255`), `rev` (`0|1`), `mir` (`0|1`), `zn` (`0|1`), `pt` (`0|1`), `pl` (`0|1`).

---

## 2. WLED Compatibility & Discovery

mDNS registers **`chaos-light.local`** on `_http._tcp` (`80`) and `_wled._tcp` (`80`, TXT `mac=<mac>`), allowing automatic discovery by **Home Assistant**, **SignalRGB**, and **LedFX**.

| Method | Endpoint | Behavior |
|---|---|---|
| `GET` | `/json` | Combined `{"state": ..., "info": ...}` WLED JSON |
| `GET` | `/json/state` | Current power, scaled brightness (`0..255`), primary/secondary `col`, `fx`, `sx`, `ix` |
| `POST` | `/json/state` | Accepts WLED JSON payloads (`on`, `bri`, `fx`, `ps`, `col`) |
| `GET` | `/json/info` | Device identity (`Chaos Light`, arch `esp32c3`, `leds.count`, `udpport: 21324`) |
| `GET` | `/json/eff` | JSON array of the 18 firmware `SCENE_NAMES` |
| `GET` | `/json/pal` | `["Default"]` |

---

## 3. Real-Time Streaming Protocols

### WebSocket Server (Port `81`)
- **Binary Frame (`0xAA` header):** `[0xAA, R0, G0, B0, R1, G1, B1, ...]` — Live streaming frame (`streamingActive = true`, auto-timeouts after `2.5s` idle).
- **Binary Frame (`0xAB` header):** `[0xAB, R0, G0, B0, ...]` — Persists frame directly into `paintBuf` (`paintOn = true`).
- **Text Frame:** Parsed via `applyWledJson(...)` for live WLED JSON control.

### UDP Ports
| Protocol | Port | Supported Packet Types |
|---|---|---|
| **DDP** (`UDP_DDP_PORT`) | `4048` | Standard 10-byte DDP header (`(pkt[0] & 0xC0) == 0x40`), byte offset & RGB pixel payload |
| **WLED UDP** (`UDP_WLED_PORT`) | `21324` | `WARLS (1)` (`[idx, R, G, B]...`), `DRGB (2)` (`[R, G, B]...` from `0`), `DNRGB (4)` (`startIdx + RGB...`) |

---

## 4. Bluetooth Low Energy (BLE GATT)

- **Advertised Name:** `Chaos Light` (`BLE_DEVICE_NAME`)
- **Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
- **Characteristic UUID:** `beb5483e-36e1-4688-b7f5-ea07361b26a8` (`READ | WRITE | WRITE_NR | NOTIFY`)

**Compact 6-Byte Binary Packet (`Read / Write / Notify`):**
`[ power (0|1), brightness (2..100), sceneIdx (0..17), R (0..255), G (0..255), B (0..255) ]`

Writing a UTF-8 JSON string starting with `{` is also accepted and routed to `applyWledJson()`.

---

## 5. NVS Storage (`Preferences` Namespace: `"c3light"`)

All settings are debounced (`1.5s` via `markDirty()` -> `flushNvsIfNeeded()`) to protect flash wear:
- **Lighting:** `on`, `bri`, `spd`, `int`, `fx`, `r`, `g`, `b`, `r2`, `g2`, `b2`, `rev`, `mir`, `zn`, `pt`, `zones`, `presets`, `paint`
- **Hardware & Network:** `cnt`, `pin`, `ord`, `ma`, `tz`, `ssid`, `pass`
- **OLED:** `opage`, `owf`, `obf`, `oas`, `omask2`, `ocon`, `oflip`, `oinv`, `ohdr`, `otoast`, `oreact`, `ocyc`, `osvr`, `osvrk`
- **Inputs & Touch:** `inmode`, `btnpin`, `ten`, `tpin`, `ts1`, `ts2`, `tsl`
- **BLE Proximity & Timers:** `proxEn`, `proxTgt`, `proxRssi`, `proxAway`, `sren`, `srh`, `srm`, `srd`, `schen`, `sonh`, `sonm`, `soffh`, `soffm`

---

## 6. Regenerating `web_ui_gz.h` After Editing `web_ui.html`

Whenever you modify `web_ui.html`, validate JavaScript syntax and rebuild `web_ui_gz.h` before compiling:

```bash
# 1. Extract and check inline JS syntax (example)
python3 -c '
import gzip, pathlib, re
html = pathlib.Path("web_ui.html").read_text()
gz = gzip.compress(html.encode("utf-8"), mtime=0)
lines = [", ".join(f"0x{b:02x}" for b in gz[i:i+16]) for i in range(0, len(gz), 16)]
out = "#pragma once\n#include <pgmspace.h>\nconst uint32_t web_ui_gz_len = " + str(len(gz)) + ";\nconst uint8_t web_ui_gz[] PROGMEM = {\n  " + ",\n  ".join(lines) + "\n};\n"
pathlib.Path("web_ui_gz.h").write_text(out)
print("Generated web_ui_gz.h:", len(gz), "bytes")
'

# 2. Compile & Upload
arduino-cli compile --upload -p /dev/ttyACM0 \
  --fqbn esp32:esp32:nologo_esp32c3_super_mini:PartitionScheme=no_ota,FlashMode=dio \
  /home/chaos/coding/esp32/c3-mini/c3_light_studio
```
