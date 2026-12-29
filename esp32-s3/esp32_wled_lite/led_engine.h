#pragma once
#include "config.h"

// ====================================================================
// WS2812B LED ENGINE & LIGHTING ANIMATIONS
// ====================================================================

static byte heatBuffer[NUM_LEDS];
static unsigned long lastLedUpdate = 0;

inline uint8_t calculateSafeBrightness(uint8_t targetBri, uint8_t r, uint8_t g, uint8_t b) {
  if (targetBri == 0) return 0;
  uint32_t quiescent_mA = NUM_LEDS * 1;
  uint32_t channelSum = (uint32_t)r + (uint32_t)g + (uint32_t)b;
  uint32_t estimatedActive_mA = (NUM_LEDS * channelSum * 20UL * targetBri) / (255UL * 255UL * 3UL);
  uint32_t total_mA = quiescent_mA + estimatedActive_mA;
  if (total_mA > MAX_POWER_MILLIAMPS && estimatedActive_mA > 0) {
    uint32_t availableActive = (MAX_POWER_MILLIAMPS > quiescent_mA) ? (MAX_POWER_MILLIAMPS - quiescent_mA) : 100;
    uint32_t scaledBri = (availableActive * targetBri) / estimatedActive_mA;
    return (uint8_t)constrain(scaledBri, 5UL, 255UL);
  }
  return targetBri;
}

inline void setLedColorOrder(String ord, bool saveToPrefs) {
  ord.toUpperCase();
  ord.trim();
  neoPixelType newType = NEO_GRB + NEO_KHZ800;
  if (ord == "RGB") newType = NEO_RGB + NEO_KHZ800;
  else if (ord == "BRG") newType = NEO_BRG + NEO_KHZ800;
  else if (ord == "RBG") newType = NEO_RBG + NEO_KHZ800;
  else if (ord == "GBR") newType = NEO_GBR + NEO_KHZ800;
  else if (ord == "BGR") newType = NEO_BGR + NEO_KHZ800;
  else ord = "GRB";

  ledColorOrder = ord;
  currentNeoType = newType;
  strip.updateType(newType);
  applyCurrentLighting(true);
  triggerOSD("ORDER: " + ord, 1200);
  Serial.printf("[LED] Color order updated: %s\n", ord.c_str());
  if (saveToPrefs) {
    prefs.putString("order", ord);
  }
}

inline void applyCurrentLighting(bool forceShow) {
  if (!powerOn) {
    strip.clear();
    if (forceShow) strip.show();
    return;
  }
  uint8_t cr = (uint16_t(redVal) * calibR) / 255;
  uint8_t cg = (uint16_t(greenVal) * calibG) / 255;
  uint8_t cb = (uint16_t(blueVal) * calibB) / 255;

  uint8_t safeBri = calculateSafeBrightness(brightness, cr, cg, cb);
  if (safeBri != appliedBrightness) {
    strip.setBrightness(safeBri);
    appliedBrightness = safeBri;
  }

  if (currentEffect == 0) { // Solid color
    uint32_t col = strip.Color(cr, cg, cb);
    for (int i = 0; i < strip.numPixels(); i++) {
      strip.setPixelColor(i, col);
    }
    if (forceShow) strip.show();
  }
}

inline void fadeAllLeds(uint8_t factor) {
  for (int i = 0; i < NUM_LEDS; i++) {
    uint32_t c = strip.getPixelColor(i);
    uint8_t r = (uint8_t)(c >> 16);
    uint8_t g = (uint8_t)(c >> 8);
    uint8_t b = (uint8_t)c;
    r = (r * (255 - factor)) >> 8;
    g = (g * (255 - factor)) >> 8;
    b = (b * (255 - factor)) >> 8;
    strip.setPixelColor(i, strip.Color(r, g, b));
  }
}

inline void setupLEDs() {
  strip.setPin(LED_PIN);
  strip.begin();
  setLedColorOrder(ledColorOrder, false);
  strip.setBrightness(brightness);
  appliedBrightness = brightness;
  gpio_set_drive_capability((gpio_num_t)LED_PIN, GPIO_DRIVE_CAP_3);

  // Instant Boot Glow: Clean calibrated warm white glow
  for (int i = 0; i < NUM_LEDS; i++) {
    strip.setPixelColor(i, strip.Color((255 * calibR) / 255, (214 * calibG) / 255, (170 * calibB) / 255));
  }
  strip.show();
  Serial.printf(">>> WS2812B 59-LED Strip Online! [Order: %s, Anti-Green: %d%%] <<<\n",
    ledColorOrder.c_str(), map(calibG, 0, 255, 0, 100));
}

inline void updateLEDs() {
  static bool lastPowerState = true;
  if (!powerOn || !serviceLeds) {
    if (lastPowerState) {
      strip.clear();
      strip.show();
      lastPowerState = false;
    }
    return;
  }
  lastPowerState = true;

  // If live streaming frames (Movie Sync or Music Sync) are active, do not overwrite with static effects
  if (isLiveStreaming) {
    if (millis() - lastStreamPacketTime < 1500) {
      return;
    }
    isLiveStreaming = false;
  }

  // De-conflict with OLED I2C: allow short settle window only if OLED is present
  if (oledFound && (millis() - lastI2cDone < 3)) return;

  static uint8_t lastR = 255, lastG = 255, lastB = 255;
  static uint8_t lastBri = 255;
  static int lastFx = -1;

  if (currentEffect == 0) {
    // 0: Solid Ambient Color
    if (redVal != lastR || greenVal != lastG || blueVal != lastB || brightness != lastBri || lastFx != 0) {
      lastR = redVal;
      lastG = greenVal;
      lastB = blueVal;
      lastBri = brightness;
      lastFx = 0;
      applyCurrentLighting(true);
    }
    return;
  }

  lastFx = currentEffect;

  unsigned long interval = map(effectSpeed, 5, 100, 50, 12);
  if (millis() - lastLedUpdate < interval) return;
  lastLedUpdate = millis();

  switch (currentEffect) {
    case 1: // 1: Rainbow Wave (Smooth 60 FPS chromatic spectrum)
      {
        static uint16_t rainbowHue = 0;
        rainbowHue += 350;
        for (int i = 0; i < strip.numPixels(); i++) {
          uint32_t pixelHue = (uint32_t)rainbowHue + (i * 65536UL / strip.numPixels());
          uint32_t c = strip.gamma32(strip.ColorHSV((uint16_t)(pixelHue & 0xFFFF)));
          if (calibG < 255) {
            uint8_t r = (uint8_t)(c >> 16);
            uint8_t g = (uint8_t)(c >> 8);
            uint8_t b = (uint8_t)c;
            g = (uint16_t(g) * calibG) / 255;
            strip.setPixelColor(i, strip.Color(r, g, b));
          } else {
            strip.setPixelColor(i, c);
          }
        }
      }
      break;

    case 2: // 2: Cyberpunk Matrix Rain (Digital Phosphor Droplets)
      fadeAllLeds(38);
      if (random(0, 10) < 4) {
        int drop = random(0, NUM_LEDS);
        strip.setPixelColor(drop, strip.Color(200, 255, 230)); // Bright tip
      }
      for (int i = 0; i < NUM_LEDS; i++) {
        uint32_t c = strip.getPixelColor(i);
        if (c > 0 && random(0, 4) == 0) {
          strip.setPixelColor(i, strip.Color(0, random(160, 255), random(30, 90)));
        }
      }
      break;

    case 3: // 3: Hyper Comet (High-Speed Bouncing Plasma)
      {
        static int cometPos = 0;
        static int cometDir = 1;
        fadeAllLeds(50);
        cometPos += cometDir;
        if (cometPos >= NUM_LEDS - 1) { cometPos = NUM_LEDS - 1; cometDir = -1; }
        else if (cometPos <= 0) { cometPos = 0; cometDir = 1; }
        strip.setPixelColor(cometPos, strip.Color(255, (255 * calibG) / 255, 255)); // Comet white core
        int tail = cometPos - cometDir;
        if (tail >= 0 && tail < NUM_LEDS) {
          strip.setPixelColor(tail, strip.Color((redVal * calibR) / 255, (greenVal * calibG) / 255, (blueVal * calibB) / 255));
        }
      }
      break;

    case 4: // 4: Fire & Lava (Organic Campfire Heat Diffusion)
      {
        for (int i = 0; i < NUM_LEDS; i++) {
          int cooled = (int)heatBuffer[i] - (int)random(0, 9);
          heatBuffer[i] = (byte)constrain(cooled, 0, 255);
        }
        for (int k = NUM_LEDS - 1; k >= 2; k--) {
          heatBuffer[k] = (heatBuffer[k - 1] + heatBuffer[k - 2] + heatBuffer[k - 2]) / 3;
        }
        if (random(0, 100) < 65) {
          int y = random(0, 6);
          heatBuffer[y] = (byte)constrain((int)heatBuffer[y] + (int)random(140, 255), 0, 255);
        }
        if (random(0, 100) < 65) {
          int y = NUM_LEDS - 1 - random(0, 6);
          heatBuffer[y] = (byte)constrain((int)heatBuffer[y] + (int)random(140, 255), 0, 255);
        }
        for (int j = 0; j < NUM_LEDS; j++) {
          byte t192 = (heatBuffer[j] * 191) / 255;
          byte ramp = (t192 & 0x3F) << 2;
          if (t192 > 0x80) {
            strip.setPixelColor(j, strip.Color(255, 255, ramp)); // Yellow-white
          } else if (t192 > 0x40) {
            strip.setPixelColor(j, strip.Color(255, ramp, 0));    // Amber-orange
          } else {
            strip.setPixelColor(j, strip.Color(ramp, 0, 0));       // Deep red
          }
        }
      }
      break;

    case 5: // 5: Aurora Plasma (Bioluminescent Cosmic Shift)
      {
        static float plasmaPhase = 0;
        plasmaPhase += 0.045;
        for (int i = 0; i < NUM_LEDS; i++) {
          float v1 = sin((i * 0.14) + plasmaPhase);
          float v2 = sin((i * 0.08) - (plasmaPhase * 0.75));
          float val = (v1 + v2 + 2.0) / 4.0;
          uint16_t hue = (uint16_t)(31000 + (val * 26000)); // Teal to Violet
          strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue, 245, 220)));
        }
      }
      break;

    case 6: // 6: Cyber Pulse (Neon Heartbeat)
      {
        static float heartPhase = 0;
        heartPhase += 0.07;
        float pulse = pow(sin(heartPhase), 8);
        float pulse2 = pow(sin(heartPhase - 0.35), 12) * 0.6;
        float totalPulse = constrain(pulse + pulse2, 0.02, 1.0);
        int center = NUM_LEDS / 2;
        for (int i = 0; i < NUM_LEDS; i++) {
          float dist = abs(i - center) / (float)center;
          float fade = max(0.05f, 1.0f - dist);
          uint8_t r = (uint8_t)(((redVal * calibR) / 255) * totalPulse * fade);
          uint8_t g = (uint8_t)(((greenVal * calibG) / 255) * totalPulse * fade);
          uint8_t b = (uint8_t)(((blueVal * calibB) / 255) * totalPulse * fade);
          strip.setPixelColor(i, strip.Color(r, g, b));
        }
      }
      break;

    case 7: // 7: Sound React — Browser WebAudio + Rhythm + Proximity Reactivity (Center-Out VU)
      {
        float finalLevel = 25.0f;
        bool browserActive = (millis() - lastBrowserAudio < BROWSER_AUDIO_TIMEOUT) && browserAudioLevel > 0.01f;
        if (browserActive) {
          finalLevel = browserAudioLevel * 700.0f;
        } else if (mediaPlaying && (millis() - lastMediaUpdate < 5000)) {
          // Live rhythmic beat simulation while track is playing
          float beat = (sin(millis() * 0.012f) * 0.5f + 0.5f) * (sin(millis() * 0.003f) * 0.3f + 0.7f);
          finalLevel = 40.0f + (beat * 500.0f);
        } else if (sonarDistanceCm <= 40.0f) {
          // Interactive ultrasonic proximity react when hand is near
          finalLevel = map(constrain((int)sonarDistanceCm, 3, 40), 40, 3, 50, 650);
        } else {
          // Gentle ambient breathing baseline
          finalLevel = 35.0f + (sin(millis() * 0.004f) * 20.0f);
        }

        int halfLen = NUM_LEDS / 2;
        int lit = constrain(map((int)finalLevel, 20, 700, 1, halfLen), 1, halfLen);
        fadeAllLeds(45);
        for (int i = 0; i <= lit; i++) {
          uint16_t hue = map(i, 0, halfLen, 24000, 0); // Cyan -> Green -> Orange -> Red
          uint32_t c = strip.gamma32(strip.ColorHSV(hue, 255, 240));
          if (halfLen + i < NUM_LEDS) strip.setPixelColor(halfLen + i, c);
          if (halfLen - i >= 0)      strip.setPixelColor(halfLen - i, c);
        }
      }
      break;

    case 8: // 8: Larson Scanner (Cylon Eye)
      {
        static int scanPos = 0;
        static int scanDir = 1;
        fadeAllLeds(42);
        scanPos += scanDir;
        if (scanPos >= NUM_LEDS - 1) { scanPos = NUM_LEDS - 1; scanDir = -1; }
        else if (scanPos <= 0) { scanPos = 0; scanDir = 1; }
        strip.setPixelColor(scanPos, strip.Color(255, 10, 0));
        if (scanPos - 1 >= 0) strip.setPixelColor(scanPos - 1, strip.Color(180, 0, 0));
        if (scanPos + 1 < NUM_LEDS) strip.setPixelColor(scanPos + 1, strip.Color(180, 0, 0));
      }
      break;

    case 9: // 9: Supernova Strobe
      fadeAllLeds(30);
      for (int k = 0; k < 2; k++) {
        int idx = random(0, NUM_LEDS);
        if (random(0, 3) == 0) {
          strip.setPixelColor(idx, strip.Color(255, 255, 255));
        } else {
          strip.setPixelColor(idx, strip.gamma32(strip.ColorHSV(random(42000, 65000), 255, 255)));
        }
      }
      break;
  }

  // Safe brightness clamping
  uint8_t safeBri = calculateSafeBrightness(brightness, redVal, greenVal, blueVal);
  if (safeBri != appliedBrightness) {
    strip.setBrightness(safeBri);
    appliedBrightness = safeBri;
  }

  // --- Sunrise Override: gradually ramp warm white from red -> orange -> white ---
  if (sunriseEnabled && sunriseTriggered) {
    unsigned long elapsed = millis() - sunriseStartMs;
    if (elapsed < SUNRISE_DURATION_MS) {
      float t = (float)elapsed / (float)SUNRISE_DURATION_MS;
      uint8_t r, g, b;
      if (t < 0.4f) {
        float p = t / 0.4f;
        r = 255;
        g = (uint8_t)(p * 80);
        b = 0;
      } else if (t < 0.7f) {
        float p = (t - 0.4f) / 0.3f;
        r = 255;
        g = (uint8_t)(80 + p * 140);
        b = (uint8_t)(p * 30);
      } else {
        float p = (t - 0.7f) / 0.3f;
        r = 255;
        g = (uint8_t)(220 + p * 35);
        b = (uint8_t)(30 + p * 180);
      }
      uint8_t dimBri = (uint8_t)(10 + t * 200);
      strip.setBrightness(dimBri);
      appliedBrightness = dimBri;
      uint32_t col = strip.Color(r, g, b);
      for (int i = 0; i < NUM_LEDS; i++) strip.setPixelColor(i, col);
    } else {
      sunriseTriggered = false; // Done rising
    }
  }

  // --- BLE Pairing Status LED Indicator (Only while focused in Bluetooth App) ---
  if (osState == OS_STATE_APP && carouselIndex == APP_BLUETOOTH) {
    static unsigned long bleBlinkMs = 0;
    static bool bleBlinkState = false;
    if (bleKeyboard.isConnected()) {
      // Solid electric blue on last 3 LEDs
      for (int i = NUM_LEDS - 3; i < NUM_LEDS; i++)
        strip.setPixelColor(i, strip.Color(0, 60, 255));
    } else {
      // Slow pulse cyan while trying to pair
      if (millis() - bleBlinkMs > 600) {
        bleBlinkMs = millis();
        bleBlinkState = !bleBlinkState;
      }
      uint8_t bleBri = bleBlinkState ? 180 : 0;
      for (int i = NUM_LEDS - 3; i < NUM_LEDS; i++)
        strip.setPixelColor(i, strip.Color(0, bleBri / 3, bleBri));
    }
  }

  strip.show();
}
