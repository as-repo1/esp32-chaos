#pragma once
#include <Arduino.h>
#include "config.h"

// ====================================================================
// ESP32-S3 ONBOARD INTERNAL RGB LED ENGINE
// Multi-State Status Monitor, Audio Beat VU Pulse, Game FX & Ambient Mirror
// ====================================================================

bool serviceRgbInternal = true;
uint8_t rgbInternalMode = 0;        // 0: Smart Status, 1: Mirror Strip, 2: Audio VU, 3: Game FX, 4: Solid Color, 5: Rainbow, 6: Breathe, 7: OFF
uint8_t rgbInternalBrightness = 80; // 0..255 (Safe default to avoid blinding user)
uint8_t rgbInternalR = 0;
uint8_t rgbInternalG = 0;
uint8_t rgbInternalB = 0;

uint8_t rgbCustomR = 0;
uint8_t rgbCustomG = 240;
uint8_t rgbCustomB = 255;
uint8_t rgbCustomColorIdx = 0;

const char* const rgbModeNames[8] = {
  "SMART STATUS",
  "STRIP MIRROR",
  "AUDIO VU BEAT",
  "GAME FX ONLY",
  "SOLID COLOR",
  "RAINBOW FLOW",
  "BREATHE GLOW",
  "MUTED / OFF"
};

const char* const rgbColorNames[8] = {
  "CYAN", "EMERALD", "VIOLET", "GOLD", "RED", "MAGENTA", "ICE BLUE", "WHITE"
};

const uint8_t rgbColorPresets[8][3] = {
  {0, 240, 255},   // Cyan
  {0, 255, 120},   // Emerald
  {180, 0, 255},   // Violet
  {255, 180, 0},   // Gold
  {255, 20, 20},   // Red
  {255, 0, 160},   // Magenta
  {60, 180, 255},  // Ice Blue
  {255, 255, 255}  // White
};

static unsigned long rgbFlashEndTime = 0;
static uint8_t rgbFlashR = 0;
static uint8_t rgbFlashG = 0;
static uint8_t rgbFlashB = 0;
static unsigned long lastInternalLedTick = 0;

inline void writeHardwareRgb(uint8_t r, uint8_t g, uint8_t b) {
  if (hwPins.internalRgbPin < 0) return;
  // Scale with master internal brightness clamp
  uint16_t scale = rgbInternalBrightness;
  uint8_t sr = (uint8_t)((r * scale) / 255UL);
  uint8_t sg = (uint8_t)((g * scale) / 255UL);
  uint8_t sb = (uint8_t)((b * scale) / 255UL);
  rgbInternalR = sr;
  rgbInternalG = sg;
  rgbInternalB = sb;
  neopixelWrite(hwPins.internalRgbPin, sr, sg, sb);
}

inline void triggerRgbFlash(uint8_t r, uint8_t g, uint8_t b, unsigned long durationMs) {
  rgbFlashR = r;
  rgbFlashG = g;
  rgbFlashB = b;
  rgbFlashEndTime = millis() + durationMs;
  writeHardwareRgb(r, g, b);
}

inline void setupInternalRgb() {
  if (hwPins.internalRgbPin >= 0) {
    pinMode(hwPins.internalRgbPin, OUTPUT);
    // Boot indication: soft Cyan pulse
    writeHardwareRgb(0, 160, 255);
    Serial.printf("[RGB] Onboard Internal RGB LED initialized on GPIO %d\n", hwPins.internalRgbPin);
  }
}

inline void updateInternalRgb() {
  if (!serviceRgbInternal || hwPins.internalRgbPin < 0) {
    if (rgbInternalR != 0 || rgbInternalG != 0 || rgbInternalB != 0) {
      writeHardwareRgb(0, 0, 0);
    }
    return;
  }

  unsigned long now = millis();
  if (now - lastInternalLedTick < 20) return; // 50 Hz smooth update
  lastInternalLedTick = now;

  // 1. High-priority transient alert flash (Game FX, clicks, alerts)
  if (now < rgbFlashEndTime) {
    writeHardwareRgb(rgbFlashR, rgbFlashG, rgbFlashB);
    return;
  }

  // 2. Mode 7: Explicitly OFF / Muted
  if (rgbInternalMode == 7) {
    writeHardwareRgb(0, 0, 0);
    return;
  }

  // 3. Mode 1: Mirror Desk WS2812B Strip
  if (rgbInternalMode == 1) {
    if (!powerOn) {
      writeHardwareRgb(0, 0, 0);
    } else {
      uint32_t c = strip.getPixelColor(0);
      uint8_t r = (c >> 16) & 0xFF;
      uint8_t g = (c >> 8) & 0xFF;
      uint8_t b = c & 0xFF;
      writeHardwareRgb(r, g, b);
    }
    return;
  }

  // 4. Mode 2: Audio Beat / VU Pulse Only
  if (rgbInternalMode == 2) {
    if (mediaPlaying) {
      float wave = (sin(now * 0.016f) + 1.0f) * 0.5f;
      float beat = (sin(now * 0.032f) + 1.0f) * 0.5f;
      uint8_t bri = (uint8_t)((wave * 0.6f + beat * 0.4f) * 255.0f);
      writeHardwareRgb((uint8_t)(bri * 0.75f), (uint8_t)(bri * 0.15f), bri); // Violet strobe
    } else {
      writeHardwareRgb(0, 0, 0);
    }
    return;
  }

  // 5. Mode 3: Game FX Only (idle off)
  if (rgbInternalMode == 3) {
    writeHardwareRgb(0, 0, 0);
    return;
  }

  // 6. Mode 4: Solid User Custom Color
  if (rgbInternalMode == 4) {
    writeHardwareRgb(rgbCustomR, rgbCustomG, rgbCustomB);
    return;
  }

  // 7. Mode 5: Autonomous Rainbow Spectrum Flow
  if (rgbInternalMode == 5) {
    float angle = (float)(now % 3000) / 3000.0f * 6.283185f;
    uint8_t r = (uint8_t)((sin(angle) * 0.5f + 0.5f) * 255.0f);
    uint8_t g = (uint8_t)((sin(angle + 2.094f) * 0.5f + 0.5f) * 255.0f);
    uint8_t b = (uint8_t)((sin(angle + 4.188f) * 0.5f + 0.5f) * 255.0f);
    writeHardwareRgb(r, g, b);
    return;
  }

  // 8. Mode 6: Breathing Glow in Custom Color
  if (rgbInternalMode == 6) {
    float breathe = (sin(now * 0.0035f) + 1.0f) * 0.5f;
    breathe = breathe * breathe; // Quadratic ease for natural respiration
    uint8_t r = (uint8_t)(rgbCustomR * breathe);
    uint8_t g = (uint8_t)(rgbCustomG * breathe);
    uint8_t b = (uint8_t)(rgbCustomB * breathe);
    writeHardwareRgb(r, g, b);
    return;
  }

  // 6. Mode 0: Smart Multi-State Status Monitor + Audio Beat VU
  // Priority A: Ultrasonic Proximity / Radar Alert (< 10cm) -> Bright Red Strobe
  if (sonarDistanceCm > 0.0f && sonarDistanceCm < 10.0f) {
    bool blink = ((now / 120) % 2) == 0;
    if (blink) writeHardwareRgb(255, 0, 0);
    else writeHardwareRgb(40, 0, 0);
    return;
  }

  // Priority B: Wi-Fi Disconnected / Station Probe -> Pulsing Cyan
  if (WiFi.status() != WL_CONNECTED) {
    float pulse = (sin(now * 0.006f) + 1.0f) * 0.5f;
    uint8_t val = (uint8_t)(pulse * 255.0f);
    writeHardwareRgb(0, (uint8_t)(val * 0.65f), val); // Pulsing Cyan
    return;
  }

  // Priority C: Media Active & Playing -> Breathing Violet with Audio Pulse
  if (mediaPlaying) {
    float breathe = (sin(now * 0.007f) + 1.0f) * 0.5f;
    float beat = (sin(now * 0.024f) + 1.0f) * 0.5f;
    uint8_t r = (uint8_t)(150 + (breathe * 60.0f) + (beat * 45.0f));
    uint8_t g = (uint8_t)(beat * 40.0f);
    uint8_t b = (uint8_t)(200 + (breathe * 55.0f));
    writeHardwareRgb(r, g, b);
    return;
  }

  // Priority D: BLE Connected -> Solid Emerald Green with subtle heartbeat
  if (bleKeyboard.isConnected()) {
    float heart = (sin(now * 0.003f) + 1.0f) * 0.5f;
    uint8_t g = (uint8_t)(160 + (heart * 95.0f));
    writeHardwareRgb(10, g, 40);
    return;
  }

  // Priority E: Idle Normal Standby -> Calm Emerald Green Pulse
  float idleBreathe = (sin(now * 0.002f) + 1.0f) * 0.5f;
  uint8_t g = (uint8_t)(50 + (idleBreathe * 110.0f));
  writeHardwareRgb(0, g, (uint8_t)(idleBreathe * 25.0f));
}
