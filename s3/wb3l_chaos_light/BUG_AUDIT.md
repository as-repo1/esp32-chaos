# WB3L Chaos Light — Bug Audit & Triage

**Audit date:** 2026-12-28  
**Target:** `wb3l_chaos_light` (Tuya WB3L / BK7231T / LibreTiny `1.14.0`)  
**Scope:** `src/main.cpp`, `src/BekenNeoPixel.cpp`, `lib/Preferences/Preferences.cpp`, `include/config.h`, `platformio.ini`, `web_ui.html`  
**Status:** **All 4 Must Fix + 7 Should Fix items fixed, OTA-flashed, and verified live on `192.168.1.3` (2026-12-28).**

---

## Summary Table

| Priority | Count | Status |
| :--- | :---: | :--- |
| **Must Fix (Required)** | 4 | **4 / 4 Fixed & Verified** |
| **Should Fix (Recommended)** | 7 | **7 / 7 Fixed & Verified** |
| **Safe to Neglect / Optional** | 6 | Deferred (JSON reserve + SSID escaping already applied) |

---

## 1. Must Fix (Required)

### 1.1 Flash Persistence Silently Drops 19 Settings (`PREFS_MAX_ENTRIES = 48`)
- **Where:** [Preferences.cpp:16](lib/Preferences/Preferences.cpp#L16), [Preferences.cpp:153](lib/Preferences/Preferences.cpp#L153), [main.cpp:1146-1180](src/main.cpp#L1146-L1180), [main.cpp:1431](src/main.cpp#L1431)
- **Problem:** `Preferences.cpp` caps flash storage at `48` keys and silently returns `0` with no error when full. `main.cpp` writes **67 unique keys** (`66` in `flushNvsNow()` + `paint` in `handlePaint()`).
- **Dropped beyond slot 48 (on a fresh flash):** `bcap` (battery mAh), `calr`, `calg`, `calb`, `tz`, `ssid`, `pass`, `sren`, `srh`, `srm`, `srd`, `schen`, `sonh`, `sonm`, `soffh`, `soffm`, `zones`, `presets`, and `paint`.
- **Why required:** Newer settings like battery capacity (`4920 mAh`), RGB calibration, custom Wi-Fi, schedules, presets, and pixel-painter patterns silently revert after reboot.
- **Fix:** Raise `PREFS_MAX_ENTRIES` from `48` to `96` (and check `sizeof(PrefStore) <= 4096` with a `static_assert`). Note: `data[768]` bytes already fits all current keys (~`370–425 B`), and bumping `PREFS_MAGIC` isn't needed if struct layout is kept compatible — or migrate cleanly.

### 1.2 Strip Feedback & `/api/notify` Bypass Brightness and `maxMa` Limit
- **Where:** [main.cpp:430-469](src/main.cpp#L430-L469)
- **Problem:** `stripFbKind` overlays (`1` = brightness bar, `2` = edge pulse, `3` = full notify) overwrite final `r, g, b` **after** brightness scaling (`scale`) and **after** the `maxMa` current limiter.
- **Why required:** Button presses and notifications flash at **100% raw brightness**, which can spike current draw and brown out a low/sagging LiPo battery (and blinds you at night when running at `2–5%` brightness).
- **Fix:** Scale overlay colors by `max(scale, 0.15f)` (or respect `briPct`) and run them through the `maxMa` budget check.

### 1.3 Screen Ambilight Turns Off LEDs Outside `monS..monE` When `ambBgM == 0`
- **Where:** [web_ui.html:1731-1743](web_ui.html#L1731-L1743), [main.cpp:1102](src/main.cpp#L1102)
- **Problem:** Only `ambBgM === 1` (*Solid Wall Color*) lights LEDs outside `monS..monE`; `ambBgM === 0` (*Follow Scene / Glow*) sends `(0, 0, 0)` (**OFF**). Firmware also defaults `monEnd` to `36` instead of `ledCount` (`59`).
- **Why required:** On a fresh config or after a reset, Screen Ambilight only lights LEDs `1–36` and leaves LEDs `37–59` completely black. *(Live device `192.168.1.3` was patched via `/api/cfg?monS=1&monE=59`.)*
- **Fix:** Default `monEnd = ledCount` when unset, add a 1-tap **Full Strip** button in the UI, and make `ambBgM === 0` either extend edge screen colors or softly fill wall LEDs instead of outputting black.

### 1.4 WLED JSON API (`/json/state` & WS Text) Doesn't Override Active Streams
- **Where:** [main.cpp:1203-1238](src/main.cpp#L1203-L1238)
- **Problem:** `applyWledJson()` never calls `clearStreamForLocalUi()` and never clears `srActive` or `pomoMode`. It also only parses a single `[r,g,b]` array (not hex strings, secondary color, `sx` speed, or `ix` intensity), and `findJsonValPos("on")` matches the first `"on"` key anywhere in the JSON body.
- **Why required:** Commands from the WLED mobile app or Home Assistant get immediately overwritten if a browser/UDP stream, Sunrise ramp, or Pomodoro timer is active.
- **Fix:** Call `clearStreamForLocalUi()` and reset `srActive = false; pomoMode = 0;` inside `applyWledJson()` when power/color/fx/preset changes.

---

## 2. Should Fix (Recommended)

### 2.1 `saveAmbCfg()` Resets `0` Values to Defaults
- **Where:** [web_ui.html:1619-1620](web_ui.html#L1619-L1620)
- **Problem:** `parseInt(v('cfgAmbSm'),10)||45` and `parseInt(v('cfgAmbBgBri'),10)||75` treat `0` as falsy, silently replacing `0` with `45` and `75`.
- **Fix:** Use `Number.isNaN(n) ? fallback : n` so `0` is preserved.

### 2.2 `/api/notify?ms=...` Uses Hardcoded `800 / 400 ms` Envelope
- **Where:** [main.cpp:458-460](src/main.cpp#L458-L460)
- **Problem:** `pulse = (rem > 400) ? ((800 - rem) / 400.0f) : (rem / 400.0f)` ignores the actual `ms` parameter. Any `ms > 800` clamps negative → `0` (invisible until the final `800 ms`).
- **Fix:** Store `stripFbDurMs` when calling `triggerStripFeedback()` and compute `half = stripFbDurMs * 0.5f`.

### 2.3 Local Automations & 3x-Tap Don't Clear Streams or Persist Power
- **Where:** [main.cpp:1702](src/main.cpp#L1702) (3x-tap), [main.cpp:1056-1065](src/main.cpp#L1056-L1065) (Sunrise/Schedule), [main.cpp:337-344](src/main.cpp#L337-L344) (Sleep timer auto-off)
- **Problem:**
  - 3x-tap sets `streamingActive = false` directly instead of `clearStreamForLocalUi()`.
  - Sunrise alarm and daily On/Off schedules don't call `clearStreamForLocalUi()` or `markDirty()`.
  - Sleep timer expiry sets `powerOn = false` without `markDirty()` (reboot restores it ON).
- **Fix:** Call `clearStreamForLocalUi()` and `markDirty()` consistently in all three paths.

### 2.4 `monS` / `monE` / `count` Bounds Aren't Cross-Clamped
- **Where:** [main.cpp:1714-1717](src/main.cpp#L1714-L1717), [main.cpp:1751-1752](src/main.cpp#L1751-L1752)
- **Problem:** Updating `monS` above old `monE` (or lowering `count` below `monE`) leaves stale out-of-range values stored in config until render time.
- **Fix:** Re-clamp `monStart = constrain(monStart, 1, ledCount)` and `monEnd = constrain(monEnd, monStart, ledCount)` at the end of `handleCfg()`.

### 2.5 `Data Pin` Field Is Misleading (Hardware SPI Is Fixed to `P16`)
- **Where:** [BekenNeoPixel.cpp:73-86](src/BekenNeoPixel.cpp#L73-L86), [web_ui.html:727](web_ui.html#L727)
- **Problem:** `GFUNC_MODE_SPI` on BK7231T always outputs MOSI on **`P16`**. Changing `Data Pin` in Settings pulls that other GPIO LOW while still driving SPI on `P16`.
- **Fix:** Lock the UI input to `16 (P16 SPI Fixed)` or reject non-`16` values in `handleCfg()`.

### 2.6 Wi-Fi Credential Update Can Hang Request or Wipe Password
- **Where:** [main.cpp:1792-1796](src/main.cpp#L1792-L1796), [web_ui.html:1875-1882](web_ui.html#L1875-L1882)
- **Problem:** `WiFi.begin()` runs *before* `server.send()`, and leaving the blank password box untouched when typing a new SSID overwrites `customPass` with `""`.
- **Fix:** Send HTTP `200` and `flushNvsNow()` *before* reconnecting Wi-Fi (or defer by `300 ms`), and only update `pass` when non-empty (or add an explicit "Open network" checkbox).

### 2.7 WebSocket Streaming Has No Backpressure & `order` Isn't Validated
- **Where:** [web_ui.html:1695-1781](web_ui.html#L1695-L1781), [main.cpp:1722-1725](src/main.cpp#L1722-L1725)
- **Problem:**
  - Browser sends binary `0xAA` frames every `33 ms` unconditionally even when `ws.bufferedAmount` is backed up (causes lag/jitter on weaker Wi-Fi like `-59 dBm`).
  - `handleCfg()` accepts any string for `order` (not limited to `RGB/GRB/BRG/GBR/RBG/BGR`).
- **Fix:** Skip a frame if `ws.bufferedAmount > 512`, and whitelist the 6 valid color orders server-side.

---

## 3. Safe to Neglect / Optional (Low Impact)

These are harmless for a single personal home controller unless you want extra polish or plan to publish the repo publicly:

| # | Location | Issue | Why Safe to Neglect |
| :--- | :--- | :--- | :--- |
| 3.1 | [config.h:40-46](include/config.h#L40-L46) | Plaintext default Wi-Fi passwords & `"12345678"` AP password | Fine for private local repo; **do fix** before pushing publicly to GitHub |
| 3.2 | [main.cpp:1282](src/main.cpp#L1282), [main.cpp:1312](src/main.cpp#L1312) | `json.reserve(1280)` is tight; `ssidStr` not JSON-escaped; `appUsed` hardcoded to `625000` (actual `628,496 B`) | Only matters if your SSID has `"`/`\` or you want exact KB in Specs |
| 3.3 | [web_ui.html:1865-1866](web_ui.html#L1865-L1866) | Blank `cfgBtnPin`/`cfgBtn2Pin` sends `NaN` → `0` (`P0`) | Only triggers if someone clears the input and hits Save |
| 3.4 | [web_ui.html:1629](web_ui.html#L1629) | Hardcoded WebSocket port `:81` | Works natively on LAN; only matters when proxying over another port |
| 3.5 | [web_ui.html:1966](web_ui.html#L1966) | Virtual strip preview ignores `bri`, `spd`, `sat`, `calR/G/B` | Cosmetic preview only; physical strip reflects real values |
| 3.6 | [web_ui.html](web_ui.html), [main.cpp:1449-1459](src/main.cpp#L1449-L1459), [main.cpp:668-845](src/main.cpp#L668-L845) | Missing `try/catch` toasts on secondary fetch calls; presets skip `sat/gam/zones/paint`; `pickSecondary` doesn't hint that `Solid` ignores Secondary; `Candle` & `Cozy Fire` share `heat[]` | Minor UX/cosmetic quirks — no crashes or data loss |

---

## 4. Hardware & Browser Notes (Not Code Bugs)

- **LiPo Voltage Safety:** WB3L (`BK7231T`) max supply is **`3.6 V`**. A fully charged 1S LiPo (`4.2 V`) wired directly to `33` risks damaging the module — use a **`3.3 V` LDO** (`HT7333` / `ME6211`) and a **`100kΩ + 100kΩ` divider** to **`ADC` (`P23`)** for accurate `4.2 → 3.3 V` tracking.
- **Color Order:** Your live board (`192.168.1.3`) was set to **`RBG`**. Run **Test R→G→B Order** in the Color Spectrum card — most WS2812B strips are **`GRB`**.
- **Screen Ambilight on HTTP:** Browsers block `getDisplayMedia()` on plain `http://192.168.1.3/`. Use Chrome/Brave's `#unsafely-treat-insecure-origin-as-secure` flag, or forward `:80`/`:81` to `http://localhost:8080` for Firefox.
- **Live Health Check (`192.168.1.3`):** Verified stable at ~`2h` uptime (`6948 s`), `451–468 Hz` loop rate, `2.26 ms` SPI frame push, `84.5 KB` free heap (`72.1 KB` min).
