#pragma once

#include <Arduino.h>

static constexpr uint8_t ONBOARD_LED_PIN = 48;

enum LedMode : uint8_t {
  LED_SOLID = 0,
  LED_BREATHE,
  LED_RAINBOW,
  LED_CURSOR,
  LED_WIFI,
  LED_OFF
};

struct LedState {
  LedMode mode = LED_SOLID;
  uint8_t r = 0;
  uint8_t g = 180;
  uint8_t b = 220;
  uint8_t brightness = 40;  // 0..255 (safe comfortable indoor default)
  uint32_t flashUntilMs = 0;
  uint8_t flashR = 255;
  uint8_t flashG = 255;
  uint8_t flashB = 255;
  uint8_t outR = 0;
  uint8_t outG = 0;
  uint8_t outB = 0;
};

static inline const char* ledModeName(LedMode m) {
  switch (m) {
    case LED_SOLID:   return "Solid";
    case LED_BREATHE: return "Breathe";
    case LED_RAINBOW: return "Rainbow";
    case LED_CURSOR:  return "Cursor";
    case LED_WIFI:    return "Wi-Fi";
    case LED_OFF:     return "Off";
  }
  return "Solid";
}

static inline void hsvToRgb(uint8_t h, uint8_t s, uint8_t v, uint8_t& r, uint8_t& g, uint8_t& b) {
  if (s == 0) { r = g = b = v; return; }
  uint8_t region = h / 43;
  uint8_t rem = (h - (region * 43)) * 6;
  uint8_t p = (v * (255 - s)) >> 8;
  uint8_t q = (v * (255 - ((s * rem) >> 8))) >> 8;
  uint8_t t = (v * (255 - ((s * (255 - rem)) >> 8))) >> 8;
  switch (region) {
    case 0:  r = v; g = t; b = p; break;
    case 1:  r = q; g = v; b = p; break;
    case 2:  r = p; g = v; b = t; break;
    case 3:  r = p; g = q; b = v; break;
    case 4:  r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
}

static inline void triggerLedFlash(LedState& st, uint8_t r, uint8_t g, uint8_t b, uint16_t ms = 70) {
  st.flashR = r;
  st.flashG = g;
  st.flashB = b;
  st.flashUntilMs = millis() + ms;
}

static inline void updateOnboardLed(LedState& st, float curNormX, float curNormY, bool wifiOk) {
  uint32_t now = millis();
  uint8_t rr = 0, gg = 0, bb = 0;

  if (now < st.flashUntilMs) {
    uint8_t br = max<uint8_t>(st.brightness, 55);
    rr = (uint16_t(st.flashR) * br) >> 8;
    gg = (uint16_t(st.flashG) * br) >> 8;
    bb = (uint16_t(st.flashB) * br) >> 8;
  } else {
    switch (st.mode) {
      case LED_SOLID: {
        rr = (uint16_t(st.r) * st.brightness) >> 8;
        gg = (uint16_t(st.g) * st.brightness) >> 8;
        bb = (uint16_t(st.b) * st.brightness) >> 8;
        break;
      }
      case LED_BREATHE: {
        float phase = (now % 2400) / 2400.0f * TWO_PI;
        float wave = 0.15f + 0.85f * (0.5f - 0.5f * cosf(phase));
        uint16_t br = uint16_t(st.brightness * wave);
        rr = (uint16_t(st.r) * br) >> 8;
        gg = (uint16_t(st.g) * br) >> 8;
        bb = (uint16_t(st.b) * br) >> 8;
        break;
      }
      case LED_RAINBOW: {
        uint8_t hue = (now / 18) & 0xFF;
        hsvToRgb(hue, 255, st.brightness, rr, gg, bb);
        break;
      }
      case LED_CURSOR: {
        uint8_t hue = uint8_t(constrain(curNormX, 0.0f, 1.0f) * 255.0f);
        uint8_t val = uint8_t(max(10.0f, st.brightness * (0.35f + 0.65f * (1.0f - constrain(curNormY, 0.0f, 1.0f)))));
        hsvToRgb(hue, 255, val, rr, gg, bb);
        break;
      }
      case LED_WIFI: {
        if (wifiOk) {
          rr = 0; gg = st.brightness; bb = st.brightness / 4;
        } else {
          bool blink = ((now / 300) % 2) == 0;
          rr = blink ? st.brightness : 0;
          gg = blink ? (st.brightness / 2) : 0;
          bb = 0;
        }
        break;
      }
      case LED_OFF:
      default:
        rr = gg = bb = 0;
        break;
    }
  }

  st.outR = rr;
  st.outG = gg;
  st.outB = bb;
  rgbLedWrite(ONBOARD_LED_PIN, rr, gg, bb);
}
