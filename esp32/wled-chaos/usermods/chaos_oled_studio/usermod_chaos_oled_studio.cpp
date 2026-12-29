#include "usermod_chaos_oled_studio.h"

const char ChaosOledStudioUsermod::_name[] PROGMEM = "ChaosOLED";
const char ChaosOledStudioUsermod::_enabled[] PROGMEM = "enabled";

void ChaosOledStudioUsermod::initOledHardware() {
  if (oledReady) return;
  if (i2c_sda < 0 || i2c_scl < 0) {
    #if defined(I2CSDAPIN) && defined(I2CSCLPIN)
    PinManagerPinType i2c[2] = { { I2CSDAPIN, true }, { I2CSCLPIN, true } };
    if (PinManager::allocateMultiplePins(i2c, 2, PinOwner::HW_I2C)) {
      i2c_sda = I2CSDAPIN;
      i2c_scl = I2CSCLPIN;
      Wire.begin(i2c_sda, i2c_scl);
    } else {
      return;
    }
    #else
    return;
    #endif
  }

  uint8_t found = 0;
  for (uint8_t a : { (uint8_t)0x3C, (uint8_t)0x3D }) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      found = a;
      break;
    }
  }
  if (!found) {
    oledReady = false;
    return;
  }

  i2cAddr = found;
  if (u8g2) {
    delete u8g2;
    u8g2 = nullptr;
  }

  if (displayType == 1) {
    u8g2 = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
  } else {
    u8g2 = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
  }
  u8g2->setI2CAddress((uint8_t)(i2cAddr << 1));
  u8g2->setBusClock(400000);
  u8g2->begin();
  oledReady = true;
  applyHardwareSettings();
  lastActivityMs = millis();
  lastCycleMs = millis();
}

void ChaosOledStudioUsermod::applyHardwareSettings() {
  if (!oledReady || !u8g2) return;
  u8g2->setFlipMode(oledFlip ? 1 : 0);
  u8g2->setContrast(dimmed ? 8 : oledContrast);
  u8g2->sendF("c", oledInv ? 0xA7 : 0xA6);
  u8g2->setPowerSave(sleepOff ? 1 : 0);
}

void ChaosOledStudioUsermod::setup() {
  if (enabled) initOledHardware();
  if (touchPin >= 0 && PinManager::allocatePin(touchPin, false, PinOwner::UM_Unspecified)) {
    pinMode(touchPin, INPUT_PULLDOWN);
    delay(10);
    touchIdleHigh = (digitalRead(touchPin) == HIGH);
  }
  lastActivityMs = millis();
  lastCycleMs = millis();
  initDone = true;
}

void ChaosOledStudioUsermod::connected() {
  lastQrText = "";
}

void ChaosOledStudioUsermod::onStateChange(uint8_t mode) {
  (void)mode;
  wakeFromActivity();
}

void ChaosOledStudioUsermod::onUpdateBegin(bool init) {
  if (init) {
    otaBusy = true;
    if (oledReady && u8g2) {
      u8g2->setPowerSave(0);
      u8g2->clearBuffer();
      u8g2->setFont(u8g2_font_helvB10_tf);
      u8g2->drawStr(14, 28, "Wi-Fi OTA");
      u8g2->setFont(u8g2_font_6x10_tf);
      u8g2->drawStr(14, 46, "Updating WLED...");
      u8g2->sendBuffer();
    }
  } else {
    otaBusy = false;
  }
}

void ChaosOledStudioUsermod::wakeFromActivity() {
  unsigned long tNow = millis();
  lastActivityMs = tNow;
  saverActive = false;
  if (dimmed) {
    dimmed = false;
    if (oledReady && u8g2) u8g2->setContrast(oledContrast);
  }
  if (sleepOff) {
    sleepOff = false;
    if (oledReady && u8g2) u8g2->setPowerSave(0);
  }
}

void ChaosOledStudioUsermod::showToast(const char* msg) {
  if (!oledToasts) return;
  snprintf(toastText, sizeof(toastText), "%s", msg);
  toastUntilMs = millis() + 1200UL;
}

void ChaosOledStudioUsermod::triggerPet(unsigned long durMs, bool allowPopup) {
  unsigned long tNow = millis();
  wakeFromActivity();
  if (allowPopup && oledPage != 2) petPopup = true;
  petUntilMs = tNow + durMs;
}

void ChaosOledStudioUsermod::stepPage(int8_t dir) {
  uint8_t mask = oledMask ? (oledMask & 0x7F) : 0x7F;
  for (uint8_t step = 1; step <= CHAOS_OLED_PAGES; step++) {
    uint8_t np = (uint8_t)((oledPage + CHAOS_OLED_PAGES + dir * step) % CHAOS_OLED_PAGES);
    if (mask & (1 << np)) {
      oledPage = np;
      lastCycleMs = millis();
      return;
    }
  }
}

void ChaosOledStudioUsermod::cycleSubStyle(int8_t dir) {
  if (oledPage == 1) {
    watchFace = (uint8_t)((watchFace + 6 + dir) % 6);
    static const char* const wfN[6] = { "Digital Bold", "Analog Dial", "Split-Flap", "Minimal", "Big Stack", "Cyber HUD" };
    showToast(wfN[watchFace]);
  } else if (oledPage == 2) {
    buddyFace = (uint8_t)((buddyFace + 5 + dir) % 5);
    static const char* const bfN[5] = { "Mochi Cute", "Cyber Visor", "Wink & Vibe", "Retro Bot", "Cozy Kitty" };
    showToast(bfN[buddyFace]);
  } else if (oledPage == 3) {
    animStyle = (uint8_t)((animStyle + 7 + dir) % 7);
    static const char* const asN[7] = { "Starfield", "Matrix Rain", "Neon Ocean", "Orbit Cube", "Stickman", "Pong Rally", "DNA Helix" };
    showToast(asN[animStyle]);
  }
}

void ChaosOledStudioUsermod::stepSetting(int8_t dir) {
  setIdx = (uint8_t)((setIdx + 12 + dir) % 12);
}

void ChaosOledStudioUsermod::applySetting() {
  switch (setIdx) {
    case 0: { // OLED Bri
      static const uint8_t lvls[5] = { 40, 95, 150, 200, 255 };
      int nx = 0;
      for (int k = 0; k < 5; k++) { if (oledContrast < lvls[k]) { nx = k; break; } }
      oledContrast = lvls[nx];
      dimmed = false;
      applyHardwareSettings();
      break;
    }
    case 1: { // LED Bri
      uint8_t pct = (uint8_t)map((long)bri, 0, 255, 0, 100);
      uint8_t npct = (pct < 25) ? 25 : ((pct < 50) ? 50 : ((pct < 75) ? 75 : ((pct < 100) ? 100 : 25)));
      bri = (uint8_t)map((long)npct, 0, 100, 0, 255);
      if (bri == 0) bri = 1;
      stateUpdated(CALL_MODE_BUTTON);
      break;
    }
    case 2: // LED Power
      toggleOnOff();
      stateUpdated(CALL_MODE_BUTTON);
      break;
    case 3: // React
      oledReact = (uint8_t)((oledReact + 1) % 4);
      break;
    case 4: { // AutoCyc
      static const uint16_t cyc[4] = { 0, 10, 20, 60 };
      int nx = 0;
      for (int k = 0; k < 4; k++) { if (autoCycleSec < cyc[k]) { nx = k; break; } }
      autoCycleSec = cyc[nx];
      lastCycleMs = millis();
      break;
    }
    case 5: { // Saver
      static const uint16_t svr[6] = { 0, 15, 20, 30, 60, 120 };
      int nx = 0;
      for (int k = 0; k < 6; k++) { if (saverSec < svr[k]) { nx = k; break; } }
      saverSec = svr[nx];
      break;
    }
    case 6: // SvrType
      saverKind = (uint8_t)((saverKind + 1) % 4);
      break;
    case 7: // Invert
      oledInv = !oledInv;
      applyHardwareSettings();
      break;
    case 8: // Flip180
      oledFlip = !oledFlip;
      applyHardwareSettings();
      break;
    case 9: // Header
      oledHdr = !oledHdr;
      break;
    case 10: // Toasts
      oledToasts = !oledToasts;
      break;
    case 11: // Sub-style cycle helper
      watchFace = (uint8_t)((watchFace + 1) % 6);
      break;
  }
}

void ChaosOledStudioUsermod::execAction(uint8_t act, bool isHoldStep) {
  static const char* const pgNames[CHAOS_OLED_PAGES] = { "Light Card", "Clock", "Companion", "Animation", "Spectrum", "QR Connect", "Settings" };
  static int8_t smartDimDir = 1;
  uint16_t modeCount = strip.getModeCount();
  if (modeCount == 0) modeCount = 1;

  switch (act) {
    case 0: break;
    case 1:
      stepPage(-1);
      showToast(pgNames[oledPage]);
      break;
    case 2:
      stepPage(1);
      showToast(pgNames[oledPage]);
      break;
    case 3:
      if (isHoldStep) break;
      toggleOnOff();
      stateUpdated(CALL_MODE_BUTTON);
      showToast(bri > 0 ? "Lights ON" : "Lights OFF");
      break;
    case 4:
      if (isHoldStep) break;
      if (bri == 0) toggleOnOff();
      effectCurrent = (uint16_t)((effectCurrent + 1) % modeCount);
      stateChanged = true;
      colorUpdated(CALL_MODE_BUTTON);
      {
        char mbuf[22];
        getEffectName(mbuf, sizeof(mbuf));
        showToast(mbuf);
      }
      break;
    case 5:
      if (isHoldStep) break;
      if (oledPage >= 1 && oledPage <= 3) {
        cycleSubStyle(1);
      } else {
        uint8_t pc = getPaletteCount();
        if (pc > 0) effectPalette = (uint8_t)((effectPalette + 1) % pc);
        colorUpdated(CALL_MODE_BUTTON);
        char pbuf[22];
        getPaletteName(pbuf, sizeof(pbuf));
        showToast(pbuf);
      }
      break;
    case 6:
      if (isHoldStep) break;
      applyPreset(presetCursor, CALL_MODE_BUTTON_PRESET);
      {
        char tbuf[20];
        snprintf(tbuf, sizeof(tbuf), "Preset #%u", presetCursor);
        showToast(tbuf);
      }
      presetCursor = (uint8_t)((presetCursor % 16) + 1);
      break;
    case 7:
      triggerPet(isHoldStep ? 800 : 1050, true);
      break;
    case 8:
    case 9: {
      int step = (act == 9) ? (isHoldStep ? 8 : 28) : (isHoldStep ? -8 : -28);
      if (act == 9 && bri == 0) bri = 2;
      int nb = constrain((int)bri + step, 2, 255);
      bri = (uint8_t)nb;
      stateUpdated(CALL_MODE_BUTTON);
      char bbuf[18];
      snprintf(bbuf, sizeof(bbuf), "Bri %d%%", (int)map((long)bri, 0, 255, 0, 100));
      showToast(bbuf);
      break;
    }
    case 10:
      if (isHoldStep) break;
      oledPage = 6;
      lastCycleMs = millis();
      showToast(pgNames[6]);
      break;
    case 11:
      if (isHoldStep) break;
      nightlightActive = !nightlightActive;
      stateUpdated(CALL_MODE_BUTTON);
      showToast(nightlightActive ? "Nightlight ON" : "Nightlight OFF");
      break;
    case 12:
      if (isHoldStep) break;
      if (bri == 0) toggleOnOff();
      effectCurrent = (uint16_t)((effectCurrent + modeCount - 1) % modeCount);
      stateChanged = true;
      colorUpdated(CALL_MODE_BUTTON);
      {
        char mbuf[22];
        getEffectName(mbuf, sizeof(mbuf));
        showToast(mbuf);
      }
      break;
    case 13: {
      if (bri == 0) bri = 2;
      if (!isHoldStep) {
        if (bri >= 245) smartDimDir = -1;
        else if (bri <= 15) smartDimDir = 1;
        else smartDimDir = -smartDimDir;
      }
      int nb = constrain((int)bri + smartDimDir * (isHoldStep ? 8 : 28), 2, 255);
      bri = (uint8_t)nb;
      if (isHoldStep && (bri >= 255 || bri <= 2)) smartDimDir = -smartDimDir;
      stateUpdated(CALL_MODE_BUTTON);
      char bbuf[18];
      snprintf(bbuf, sizeof(bbuf), "Bri %d%%", (int)map((long)bri, 0, 255, 0, 100));
      showToast(bbuf);
      break;
    }
  }
}

bool ChaosOledStudioUsermod::handleButton(uint8_t b) {
  if (!enabled || b >= 2) return false;
  if (buttons[b].type != BTN_TYPE_PUSH && buttons[b].type != BTN_TYPE_PUSH_ACT_HIGH) return false;

  unsigned long tNow = millis();
  BtnTrack& tr = btns[b];
  bool raw = isButtonPressed(b);

  if (raw != tr.lastRaw) {
    tr.lastRaw = raw;
    tr.debMs = tNow;
  }
  if ((tNow - tr.debMs) > 35 && raw != tr.state) {
    tr.state = raw;
    if (tr.state) {
      wakeFromActivity();
      tr.pressMs = tNow;
      tr.longFired = false;
    } else if (!tr.longFired && !comboFired) {
      tr.taps++;
      tr.relMs = tNow;
    } else {
      uint8_t holdAct = (b == 0) ? btn1Long : btn2Long;
      if (tr.longFired && holdAct == 7 && petUntilMs > tNow + 800UL) petUntilMs = tNow + 800UL;
      tr.taps = 0;
    }
  }

  // Dual-button combo (Left + Right together)
  if (buttons.size() >= 2 && buttons[1].pin >= 0 && buttons[1].type != BTN_TYPE_NONE) {
    if (btns[0].state && btns[1].state && !comboFired &&
        (tNow - btns[0].pressMs < 380) && (tNow - btns[1].pressMs < 380)) {
      comboFired = true;
      btns[0].taps = btns[1].taps = 0;
      btns[0].longFired = btns[1].longFired = true;
      execAction(btnCombo, false);
    } else if (!btns[0].state && !btns[1].state) {
      comboFired = false;
    }
  }

  uint8_t actS = (b == 0) ? btn1Short : btn2Short;
  uint8_t actD = (b == 0) ? btn1Double : btn2Double;
  uint8_t actL = (b == 0) ? btn1Long : btn2Long;
  bool dualMode = (buttons.size() >= 2 && buttons[1].pin >= 0 && buttons[1].type != BTN_TYPE_NONE);

  if (tr.state && !comboFired) {
    if (!tr.longFired && (tNow - tr.pressMs >= 450)) {
      tr.longFired = true;
      tr.taps = 0;
      tr.holdTickMs = tNow;
      if (oledPage == 6) {
        if (dualMode) { if (b == 0) stepSetting(-1); else applySetting(); }
        else stepSetting(1);
      } else if (actL == 7) {
        triggerPet(850, true);
      } else {
        execAction(actL, (actL == 8 || actL == 9 || actL == 13));
      }
    } else if (tr.longFired) {
      if (oledPage == 6) {
        if (tNow - tr.holdTickMs >= 260) {
          tr.holdTickMs = tNow;
          if (dualMode) { if (b == 0) stepSetting(-1); else applySetting(); }
          else stepSetting(1);
        }
      } else if (actL == 7) {
        triggerPet(800, true);
      } else if ((actL == 8 || actL == 9 || actL == 13) && (tNow - tr.holdTickMs >= 55)) {
        tr.holdTickMs = tNow;
        execAction(actL, true);
      } else if ((actL == 1 || actL == 2 || actL == 4 || actL == 12) && (tNow - tr.holdTickMs >= 550)) {
        tr.holdTickMs = tNow;
        execAction(actL, false);
      }
    }
  }

  if (tr.taps > 0 && !tr.state) {
    bool instantSingle = (tr.taps == 1 && actD == 0 && oledPage != 6);
    if (tr.taps >= 2) {
      tr.taps = 0;
      if (oledPage == 6) {
        execAction((b == 0 && dualMode) ? 1 : 2, false);
      } else {
        execAction(actD, false);
      }
    } else if (instantSingle || (tNow - tr.relMs >= 240)) {
      tr.taps = 0;
      if (oledPage == 6) {
        if (dualMode) { if (b == 0) stepSetting(1); else applySetting(); }
        else applySetting();
      } else {
        execAction(actS, false);
      }
    }
  }

  return true; // Handled cleanly by ChaosOLED without WLED default interference
}

void ChaosOledStudioUsermod::pollTouch() {
  if (touchPin < 0) return;
  unsigned long tNow = millis();
  static bool lastRaw = false, tState = false, longFired = false;
  static unsigned long debMs = 0, pressMs = 0;

  bool raw = ((digitalRead(touchPin) == HIGH) != touchIdleHigh);
  if (raw != lastRaw) { lastRaw = raw; debMs = tNow; }
  if ((tNow - debMs) > 35 && raw != tState) {
    tState = raw;
    if (tState) {
      pressMs = tNow;
      longFired = false;
      triggerPet(1050, oledPage != 2);
    } else if (longFired && petUntilMs > tNow + 800UL) {
      petUntilMs = tNow + 800UL;
    }
  }
  if (tState && (tNow - pressMs >= 350)) {
    longFired = true;
    triggerPet(800, true);
  }
}

void ChaosOledStudioUsermod::getEffectName(char* out, size_t maxLen) {
  uint8_t n = extractModeName(effectCurrent, JSON_mode_names, out, maxLen - 1);
  if (n >= 5 && out[0] == ' ' && (uint8_t)out[1] > 127) {
    memmove(out, out + 5, strlen(out + 5) + 1);
  }
  if (!out[0]) snprintf(out, maxLen, "FX %u", effectCurrent);
}

void ChaosOledStudioUsermod::getPaletteName(char* out, size_t maxLen) {
  uint8_t n = extractModeName(effectPalette, JSON_palette_names, out, maxLen - 1);
  if (n >= 2 && out[0] == '*' && out[1] == ' ') {
    memmove(out, out + 2, strlen(out + 2) + 1);
  }
  if (!out[0]) snprintf(out, maxLen, "Palette %u", effectPalette);
}

void ChaosOledStudioUsermod::ensureQrCached(const String& txt) {
  if (txt == lastQrText && qrSize > 0) return;
  lastQrText = txt;
  QRCode qrcode;
  uint8_t qbuf[qrcode_getBufferSize(3)];
  qrcode_initText(&qrcode, qbuf, 3, ECC_LOW, txt.c_str());
  qrSize = qrcode.size;
  memset(qrBits, 0, sizeof(qrBits));
  for (int y = 0; y < qrSize; y++) {
    for (int x = 0; x < qrSize; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        int idx = y * qrSize + x;
        if ((idx >> 3) < (int)sizeof(qrBits)) qrBits[idx >> 3] |= (1 << (idx & 7));
      }
    }
  }
}

void ChaosOledStudioUsermod::drawDots(uint8_t page) {
  if (!oledHdr) return;
  int x = 101;
  for (uint8_t i = 0; i < CHAOS_OLED_PAGES; i++) {
    if (i == page) { u8g2->drawRBox(x, 4, 5, 3, 1); x += 7; }
    else           { u8g2->drawBox(x, 5, 2, 2); x += 3; }
  }
}

void ChaosOledStudioUsermod::drawHeader(uint8_t page, bool showDivider) {
  if (!oledHdr) return;

  // Left: 5-bar RSSI signal indicator (x = 1..14)
  if (WLED_CONNECTED) {
    int rssi = WiFi.RSSI();
    int bars = (rssi >= -55) ? 5 : ((rssi >= -65) ? 4 : ((rssi >= -75) ? 3 : ((rssi >= -85) ? 2 : 1)));
    static const uint8_t bh[5] = { 2, 4, 5, 7, 9 };
    for (int k = 0; k < 5; k++) {
      int bx = 1 + k * 3;
      if (k < bars) u8g2->drawBox(bx, 10 - bh[k], 2, bh[k]);
      else          u8g2->drawBox(bx, 9, 2, 1);
    }
  } else {
    u8g2->drawCircle(7, 6, 3);
    u8g2->drawPixel(7, 6);
  }

  // Center: Time with NO battery icon (dead center of 128px screen)
  u8g2->setFont(u8g2_font_5x7_tf);
  char tbuf[14];
  if (nightlightActive) {
    uint32_t remMs = (nightlightDelayMs > (millis() - nightlightStartTime)) ? (nightlightDelayMs - (millis() - nightlightStartTime)) : 0;
    unsigned long remS = remMs / 1000UL;
    snprintf(tbuf, sizeof(tbuf), "NL %02lu:%02lu", remS / 60UL, remS % 60UL);
  } else if (year(localTime) >= 2023) {
    snprintf(tbuf, sizeof(tbuf), "%02d:%02d:%02d", hour(localTime), minute(localTime), second(localTime));
  } else {
    snprintf(tbuf, sizeof(tbuf), "--:--:--");
  }
  int tw = u8g2->getStrWidth(tbuf);
  u8g2->drawStr((128 - tw) / 2, 8, tbuf);

  drawDots(page);

  if (showDivider) {
    for (int dx = 2; dx < 126; dx += 3) u8g2->drawPixel(dx, 13);
  }
}

void ChaosOledStudioUsermod::drawHeart(int cx, int cy) {
  static const uint8_t rows[6] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
  for (int ry = 0; ry < 6; ry++) {
    for (int rx = 0; rx < 7; rx++) {
      if (rows[ry] & (1 << (6 - rx))) u8g2->drawPixel(cx - 3 + rx, cy - 3 + ry);
    }
  }
}

void ChaosOledStudioUsermod::drawSparkle(int cx, int cy, bool big) {
  int arm = big ? 2 : 1;
  u8g2->drawHLine(cx - arm, cy, arm * 2 + 1);
  u8g2->drawVLine(cx, cy - arm, arm * 2 + 1);
}

void ChaosOledStudioUsermod::drawCardPage(unsigned long nowMs) {
  (void)nowMs;
  drawHeader(0, true);
  char fxName[24];
  getEffectName(fxName, sizeof(fxName));
  u8g2->setFont(u8g2_font_helvB10_tf);
  u8g2->drawStr(3, 31, fxName);

  // Power badge
  u8g2->setFont(u8g2_font_5x7_tf);
  if (bri > 0) {
    u8g2->drawRBox(96, 19, 29, 13, 3);
    u8g2->setDrawColor(0);
    u8g2->drawStr(105, 28, "ON");
    u8g2->setDrawColor(1);
  } else {
    u8g2->drawRFrame(96, 19, 29, 13, 3);
    u8g2->drawStr(102, 28, "OFF");
  }

  // Brightness bar + %
  int pct = (bri > 0) ? (int)map((long)bri, 1, 255, 1, 100) : 0;
  u8g2->drawRFrame(3, 39, 88, 7, 3);
  if (pct > 0) {
    int fw = (int)map((long)pct, 0, 100, 4, 84);
    u8g2->drawRBox(5, 41, fw, 3, 1);
  }
  char bbuf[8];
  snprintf(bbuf, sizeof(bbuf), "%3d%%", pct);
  u8g2->drawStr(96, 45, bbuf);

  // Bottom status line (Palette or IP)
  u8g2->drawDisc(5, 57, 2);
  char ipBuf[24];
  if (WLED_CONNECTED) {
    IPAddress ip = Network.localIP();
    snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  } else {
    snprintf(ipBuf, sizeof(ipBuf), "AP: %s", apSSID);
  }
  u8g2->drawStr(12, 60, ipBuf);
}

void ChaosOledStudioUsermod::drawWatchfacePage(unsigned long nowMs) {
  bool hasT = (year(localTime) >= 2023);
  static const char* const wdNames[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
  static const char* const moNames[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  char dateBuf[20] = "SYNCING NTP";
  if (hasT) {
    uint8_t wd = (uint8_t)((weekday(localTime) - 1) % 7);
    uint8_t mo = (uint8_t)((month(localTime) - 1) % 12);
    snprintf(dateBuf, sizeof(dateBuf), "%s, %02d %s", wdNames[wd], day(localTime), moNames[mo]);
  }
  int pct = (bri > 0) ? (int)map((long)bri, 1, 255, 1, 100) : 0;

  if (watchFace == 0) {
    drawHeader(1, true);
    char hm[8] = "--:--", sc[4] = "--";
    if (hasT) {
      snprintf(hm, sizeof(hm), "%02d:%02d", hour(localTime), minute(localTime));
      snprintf(sc, sizeof(sc), "%02d", second(localTime));
    }
    u8g2->setFont(u8g2_font_logisoso22_tn);
    int tw = u8g2->getStrWidth(hm);
    u8g2->drawStr((102 - tw) / 2 + 2, 42, hm);

    u8g2->setFont(u8g2_font_5x7_tf);
    u8g2->drawRFrame(105, 25, 20, 14, 3);
    u8g2->drawStr(110, 35, sc);

    int sw = hasT ? (int)map((long)second(localTime), 0, 59, 4, 122) : 12;
    u8g2->drawRBox(3, 47, sw, 2, 1);

    u8g2->drawStr(3, 60, dateBuf);
    char pbuf[8];
    if (bri > 0) snprintf(pbuf, sizeof(pbuf), "%3d%%", pct); else snprintf(pbuf, sizeof(pbuf), " OFF");
    u8g2->drawStr(99, 60, pbuf);
  } else if (watchFace == 1) {
    drawHeader(1, false);
    const int cx = 31, cy = 38, rad = 23;
    u8g2->drawCircle(cx, cy, rad);
    for (int k = 0; k < 12; k++) {
      float a = k * (PI / 6.0f);
      int rIn = (k % 3 == 0) ? (rad - 4) : (rad - 2);
      u8g2->drawLine(cx + (int)roundf(sinf(a) * rIn), cy - (int)roundf(cosf(a) * rIn),
                     cx + (int)roundf(sinf(a) * (rad - 1)), cy - (int)roundf(cosf(a) * (rad - 1)));
    }
    if (hasT) {
      float ah = ((hour(localTime) % 12) + minute(localTime) / 60.0f) * (PI / 6.0f);
      float am = (minute(localTime) + second(localTime) / 60.0f) * (PI / 30.0f);
      float as = second(localTime) * (PI / 30.0f);
      u8g2->drawLine(cx, cy, cx + (int)roundf(sinf(ah) * 12), cy - (int)roundf(cosf(ah) * 12));
      u8g2->drawLine(cx, cy, cx + (int)roundf(sinf(am) * 18), cy - (int)roundf(cosf(am) * 18));
      u8g2->drawLine(cx, cy, cx + (int)roundf(sinf(as) * 20), cy - (int)roundf(cosf(as) * 20));
    }
    u8g2->drawDisc(cx, cy, 2);

    u8g2->setFont(u8g2_font_helvB10_tf);
    char hm[8] = "--:--";
    if (hasT) snprintf(hm, sizeof(hm), "%02d:%02d", hour(localTime), minute(localTime));
    u8g2->drawStr(62, 31, hm);
    u8g2->setFont(u8g2_font_5x7_tf);
    u8g2->drawStr(62, 43, dateBuf);
    for (int dx = 62; dx < 124; dx += 3) u8g2->drawPixel(dx, 49);
    char fxBuf[16];
    getEffectName(fxBuf, 11);
    char stBuf[20];
    if (bri > 0) snprintf(stBuf, sizeof(stBuf), "%s %d%%", fxBuf, pct); else snprintf(stBuf, sizeof(stBuf), "Lights OFF");
    u8g2->drawStr(62, 60, stBuf);
  } else if (watchFace == 2) {
    drawHeader(1, false);
    u8g2->drawRFrame(8, 16, 50, 32, 4);
    u8g2->drawRFrame(70, 16, 50, 32, 4);
    char hb[4] = "--", mb[4] = "--";
    if (hasT) {
      snprintf(hb, sizeof(hb), "%02d", hour(localTime));
      snprintf(mb, sizeof(mb), "%02d", minute(localTime));
    }
    u8g2->setFont(u8g2_font_logisoso18_tn);
    u8g2->drawStr(19, 41, hb);
    u8g2->drawStr(81, 41, mb);
    u8g2->setDrawColor(0);
    u8g2->drawHLine(9, 32, 48);
    u8g2->drawHLine(71, 32, 48);
    u8g2->setDrawColor(1);
    if ((nowMs / 500) % 2 == 0) {
      u8g2->drawDisc(64, 27, 2);
      u8g2->drawDisc(64, 37, 2);
    }
    u8g2->setFont(u8g2_font_5x7_tf);
    char sb[6] = ":--";
    if (hasT) snprintf(sb, sizeof(sb), ":%02d", second(localTime));
    u8g2->drawStr(8, 60, sb);
    u8g2->drawStr(34, 60, dateBuf);
    char pb[6];
    if (bri > 0) snprintf(pb, sizeof(pb), "%3d%%", pct); else snprintf(pb, sizeof(pb), "OFF");
    u8g2->drawStr(102, 60, pb);
  } else if (watchFace == 3) {
    drawHeader(1, false);
    char hm[8] = "--:--";
    if (hasT) snprintf(hm, sizeof(hm), "%02d:%02d", hour(localTime), minute(localTime));
    u8g2->setFont(u8g2_font_logisoso22_tn);
    int tw = u8g2->getStrWidth(hm);
    u8g2->drawStr((128 - tw) / 2, 43, hm);
    u8g2->setFont(u8g2_font_5x7_tf);
    int dw = u8g2->getStrWidth(dateBuf);
    u8g2->drawStr((128 - dw) / 2, 58, dateBuf);
  } else if (watchFace == 4) {
    drawHeader(1, false);
    char hb[4] = "--", mb[4] = "--", sb[5] = ":--", db[12] = "SYNC";
    if (hasT) {
      uint8_t wd = (uint8_t)((weekday(localTime) - 1) % 7);
      snprintf(hb, sizeof(hb), "%02d", hour(localTime));
      snprintf(mb, sizeof(mb), "%02d", minute(localTime));
      snprintf(sb, sizeof(sb), ":%02d", second(localTime));
      snprintf(db, sizeof(db), "%s %02d", wdNames[wd], day(localTime));
    }
    u8g2->setFont(u8g2_font_logisoso22_tn);
    u8g2->drawStr(6, 38, hb);
    u8g2->drawStr(30, 62, mb);
    u8g2->setFont(u8g2_font_5x7_tf);
    u8g2->drawStr(80, 24, db);
    u8g2->setFont(u8g2_font_helvB10_tf);
    u8g2->drawStr(80, 39, sb);
    u8g2->setFont(u8g2_font_5x7_tf);
    char fx[10];
    getEffectName(fx, sizeof(fx));
    u8g2->drawStr(80, 50, fx);
    u8g2->drawRFrame(80, 54, 44, 6, 2);
    if (bri > 0) u8g2->drawRBox(82, 56, (int)map((long)bri, 1, 255, 2, 40), 2, 1);
  } else {
    drawHeader(1, false);
    u8g2->drawHLine(0, 12, 8); u8g2->drawVLine(0, 12, 8);
    u8g2->drawHLine(120, 12, 8); u8g2->drawVLine(127, 12, 8);
    u8g2->drawHLine(0, 63, 8); u8g2->drawVLine(0, 56, 8);
    u8g2->drawHLine(120, 63, 8); u8g2->drawVLine(127, 56, 8);

    u8g2->setFont(u8g2_font_helvB14_tf);
    char hm[8] = "--:--";
    if (hasT) snprintf(hm, sizeof(hm), "%02d:%02d", hour(localTime), minute(localTime));
    u8g2->drawStr(5, 33, hm);
    u8g2->setFont(u8g2_font_5x7_tf);
    if (hasT) {
      char buf[16];
      snprintf(buf, sizeof(buf), ":%02d %02d/%02d", second(localTime), day(localTime), month(localTime));
      u8g2->drawStr(69, 23, buf);
    }
    char rbuf[16];
    snprintf(rbuf, sizeof(rbuf), "RSSI:%d", WiFi.RSSI());
    u8g2->drawStr(69, 32, rbuf);
    u8g2->drawHLine(4, 37, 120);
    char fx[14], line2[26], line3[26];
    getEffectName(fx, sizeof(fx));
    snprintf(line2, sizeof(line2), "%s S:%u I:%u", fx, effectSpeed, effectIntensity);
    snprintf(line3, sizeof(line3), "BRI:%d%% MEM:%uK", pct, (unsigned)(ESP.getFreeHeap() / 1024));
    u8g2->drawStr(4, 47, line2);
    u8g2->drawStr(4, 58, line3);
  }
}

void ChaosOledStudioUsermod::drawBuddyFacePage(unsigned long nowMs) {
  // When PETTED: top bar is HIDDEN -> full 128x64 canvas with squishy cute-face crescent eyes & U-smile!
  if (nowMs < petUntilMs) {
    int bob = (int)roundf(sinf(nowMs * 0.0085f) * 2.0f);

    for (int ex : { 40, 88 }) {
      int ey = 27 + bob;
      u8g2->drawDisc(ex, ey, 11);
      u8g2->setDrawColor(0);
      u8g2->drawDisc(ex, ey + 3, 8);
      u8g2->drawBox(ex - 12, ey + 1, 25, 14);
      u8g2->setDrawColor(1);
    }

    for (int k = 0; k < 3; k++) {
      int bxL = 19 + k * 4, bxR = 99 + k * 4, by = 34 + bob;
      u8g2->drawLine(bxL, by + 2, bxL + 1, by);
      u8g2->drawLine(bxR, by + 2, bxR + 1, by);
    }

    int sy = 33 + bob;
    u8g2->drawDisc(64, sy, 6);
    u8g2->setDrawColor(0);
    u8g2->drawDisc(64, sy - 2, 5);
    u8g2->drawBox(56, sy - 8, 17, 9);
    u8g2->setDrawColor(1);

    int h1y = 28 - (int)fmodf(nowMs * 0.018f, 20.0f);
    int h2y = 32 - (int)fmodf((nowMs + 550) * 0.016f, 22.0f);
    int h1x = 13 + (int)roundf(sinf(nowMs * 0.005f) * 2.0f);
    int h2x = 114 + (int)roundf(cosf(nowMs * 0.005f) * 2.0f);
    drawHeart(h1x, h1y);
    drawHeart(h2x, h2y);

    bool spPhase = ((nowMs / 220) % 2) == 0;
    drawSparkle(22, 10 + bob, spPhase);
    drawSparkle(105, 12 + bob, !spPhase);

    for (int k = 0; k < 16; k++) {
      float env = sinf((k + 0.5f) * PI / 16.0f);
      float wave = 0.5f + 0.5f * sinf(nowMs * 0.011f - k * 0.45f);
      int bh = (int)roundf(2.0f + env * wave * 5.0f);
      u8g2->drawRBox(9 + k * 7, 61 - bh, 4, bh, 1);
    }
    return;
  }

  drawHeader(2, false);
  unsigned long bMod = nowMs % 4200UL;
  uint8_t blinkStage = (bMod < 40 || (bMod >= 130 && bMod < 170)) ? 1 : ((bMod >= 40 && bMod < 130) ? 2 : 0);
  int lookX = (int)roundf(sinf(nowMs * 0.0014f) * 4.5f);

  if (buddyFace == 0) {
    // CUTE-FACE MOCHI (not cat face!)
    int bob = (bri > 0) ? (int)roundf(sinf(nowMs * 0.0028f) * 1.2f) : 0;
    int eyeLx = 28, eyeRx = 76, eyeY = 18 + bob;
    if (bri == 0 || blinkStage == 2) {
      u8g2->drawRBox(eyeLx, eyeY + 9, 24, 3, 1);
      u8g2->drawRBox(eyeRx, eyeY + 9, 24, 3, 1);
      if (bri == 0) {
        u8g2->setFont(u8g2_font_5x7_tf);
        u8g2->drawStr(108, 24, ((nowMs / 600) % 2) ? "zZ" : "Zz");
      }
    } else if (blinkStage == 1) {
      u8g2->drawRBox(eyeLx, eyeY + 6, 24, 10, 4);
      u8g2->drawRBox(eyeRx, eyeY + 6, 24, 10, 4);
    } else {
      u8g2->drawRBox(eyeLx, eyeY, 24, 22, 8);
      u8g2->drawRBox(eyeRx, eyeY, 24, 22, 8);
      int px = 12 + lookX, py = 11;
      u8g2->setDrawColor(0);
      u8g2->drawDisc(eyeLx + px, eyeY + py, 4);
      u8g2->drawDisc(eyeRx + px, eyeY + py, 4);
      u8g2->setDrawColor(1);
      u8g2->drawPixel(eyeLx + px - 1, eyeY + py - 1);
      u8g2->drawPixel(eyeRx + px - 1, eyeY + py - 1);
    }
    if (bri > 0) {
      u8g2->drawHLine(59, 46 + bob, 10);
      u8g2->drawPixel(58, 45 + bob);
      u8g2->drawPixel(69, 45 + bob);
    } else {
      u8g2->drawCircle(64, 46, 2);
    }
    // Live bottom 12-bar strip meter sampled directly from WLED strip
    static float smLvl[12] = {0};
    uint16_t len = max((uint16_t)1, strip.getLengthTotal());
    for (int k = 0; k < 12; k++) {
      uint16_t pxIdx = (uint16_t)(((uint32_t)k * len) / 12);
      uint32_t col = (bri > 0) ? strip.getPixelColor(pxIdx) : 0;
      float target = (float)(((col >> 16) & 0xFF) + ((col >> 8) & 0xFF) + (col & 0xFF)) / 3.0f;
      smLvl[k] = smLvl[k] * 0.6f + target * 0.4f;
      int bh = constrain((int)map((long)roundf(smLvl[k]), 0, 255, 2, 9), 2, 9);
      u8g2->drawRBox(5 + k * 10, 62 - bh, 7, bh, 2);
    }
  } else if (buddyFace == 1) {
    // CYBER VISOR
    u8g2->drawRFrame(10, 17, 108, 26, 6);
    int scanX = 28 + (int)(36.0f * (1.0f + sinf(nowMs * 0.0045f)));
    u8g2->drawRBox(scanX - 10, 24, 20, 12, 3);
    u8g2->setDrawColor(0);
    u8g2->drawBox(scanX - 3, 27, 6, 6);
    u8g2->setDrawColor(1);
    for (int m = 0; m < 7; m++) {
      int mh = (bri > 0) ? (2 + (int)(sinf(nowMs * 0.01f + m) * 4 + 4)) : 2;
      u8g2->drawRBox(41 + m * 7, 56 - mh / 2, 4, mh, 1);
    }
  } else if (buddyFace == 2) {
    // WINK & HEARTS
    bool wink = ((nowMs % 2600) < 420);
    u8g2->drawRBox(30, 20, 22, 22, 8);
    u8g2->setDrawColor(0);
    u8g2->drawDisc(41 + (lookX / 2), 31, 4);
    u8g2->setDrawColor(1);
    u8g2->drawPixel(40 + (lookX / 2), 29);
    if (wink || blinkStage > 0) {
      u8g2->drawLine(76, 30, 86, 25); u8g2->drawLine(76, 30, 86, 35);
      u8g2->drawLine(76, 31, 86, 26); u8g2->drawLine(76, 31, 86, 36);
    } else {
      u8g2->drawRBox(74, 20, 22, 22, 8);
      u8g2->setDrawColor(0);
      u8g2->drawDisc(85 + (lookX / 2), 31, 4);
      u8g2->setDrawColor(1);
      u8g2->drawPixel(84 + (lookX / 2), 29);
    }
    u8g2->drawRBox(54, 48, 20, 7, 3);
    u8g2->setDrawColor(0);
    u8g2->drawBox(54, 46, 20, 4);
    u8g2->setDrawColor(1);
    int hy = 38 - (int)fmodf(nowMs * 0.015f, 24.0f);
    int hx = 108 + (int)roundf(sinf(nowMs * 0.006f) * 3.0f);
    drawHeart(hx, hy);
  } else if (buddyFace == 3) {
    // RETRO BOT
    int sx = (int)roundf(sinf(nowMs * 0.002f) * 6.0f);
    if (blinkStage == 2) {
      u8g2->drawBox(26, 28, 28, 3);
      u8g2->drawBox(74, 28, 28, 3);
    } else {
      u8g2->drawRBox(26, 18, 28, 20, 3);
      u8g2->drawRBox(74, 18, 28, 20, 3);
      u8g2->setDrawColor(0);
      u8g2->drawBox(36 + sx, 24, 8, 8);
      u8g2->drawBox(84 + sx, 24, 8, 8);
      u8g2->setDrawColor(1);
    }
    u8g2->drawHLine(52, 47, 24);
    for (int k = 0; k < 16; k++) {
      if (((nowMs / 120 + k * 3) % 5) == 0) u8g2->drawBox(16 + k * 6, 56, 4, 4);
      else                                 u8g2->drawPixel(17 + k * 6, 58);
    }
  } else {
    // COZY KITTY
    int ew = ((nowMs / 900) % 4 == 0) ? 1 : 0;
    u8g2->drawTriangle(22, 24, 28, 13 + ew, 40, 22);
    u8g2->drawTriangle(106, 24, 100, 13, 88, 22);
    bool happy = ((nowMs / 2500) % 2 == 0) || blinkStage == 2 || (bri == 0);
    if (happy) {
      u8g2->drawLine(34, 36, 42, 29); u8g2->drawLine(42, 29, 50, 36);
      u8g2->drawLine(78, 36, 86, 29); u8g2->drawLine(86, 29, 94, 36);
    } else {
      u8g2->drawDisc(42, 34, 7); u8g2->drawDisc(86, 34, 7);
      u8g2->setDrawColor(0);
      u8g2->drawDisc(42 + lookX / 2, 34, 3);
      u8g2->drawDisc(86 + lookX / 2, 34, 3);
      u8g2->setDrawColor(1);
    }
    u8g2->drawLine(14, 34, 26, 36); u8g2->drawLine(14, 41, 26, 41);
    u8g2->drawLine(114, 34, 102, 36); u8g2->drawLine(114, 41, 102, 41);
    u8g2->drawCircle(61, 47, 3); u8g2->drawCircle(67, 47, 3);
    u8g2->setDrawColor(0); u8g2->drawBox(57, 43, 14, 4); u8g2->setDrawColor(1);
  }
}

void ChaosOledStudioUsermod::drawAnimPage(unsigned long nowMs) {
  drawHeader(3, false);
  static unsigned long lastAnimMs = 0;
  float dt = (lastAnimMs == 0) ? 0.036f : constrain((nowMs - lastAnimMs) * 0.001f, 0.005f, 0.08f);
  lastAnimMs = nowMs;

  if (animStyle == 0) {
    struct Star3D { float x, y, z; };
    static Star3D stars[24];
    static bool sInit = false;
    if (!sInit) {
      sInit = true;
      for (int k = 0; k < 24; k++) { stars[k].x = random(-60, 61); stars[k].y = random(-25, 26); stars[k].z = random(10, 100); }
    }
    for (int k = 0; k < 24; k++) {
      float pz = stars[k].z;
      stars[k].z -= dt * 42.0f;
      if (stars[k].z <= 2.0f) { stars[k].x = random(-60, 61); stars[k].y = random(-25, 26); stars[k].z = 98.0f; pz = 98.0f; }
      int sx = 64 + (int)(stars[k].x * 42.0f / stars[k].z);
      int sy = 39 + (int)(stars[k].y * 36.0f / stars[k].z);
      int px = 64 + (int)(stars[k].x * 42.0f / min(99.0f, pz + 4.0f));
      int py = 39 + (int)(stars[k].y * 36.0f / min(99.0f, pz + 4.0f));
      if (sx >= 0 && sx < 128 && sy >= 14 && sy < 64) {
        u8g2->drawLine(px, py, sx, sy);
        if (stars[k].z < 35.0f) u8g2->drawDisc(sx, sy, 1);
      }
    }
  } else if (animStyle == 1) {
    static float dropY[16], dropSpd[16];
    static bool rInit = false;
    if (!rInit) { rInit = true; for (int k = 0; k < 16; k++) { dropY[k] = random(-30, 48); dropSpd[k] = random(24, 56); } }
    for (int c = 0; c < 16; c++) {
      dropY[c] += dropSpd[c] * dt;
      if (dropY[c] > 80.0f) { dropY[c] = random(-20, 0); dropSpd[c] = random(24, 56); }
      int x = 3 + c * 8;
      for (int t = 0; t < 5; t++) {
        int y = 14 + (int)dropY[c] - t * 6;
        if (y >= 15 && y < 62) {
          if (t == 0) u8g2->drawBox(x, y, 3, 4);
          else if (t < 3) u8g2->drawBox(x + 1, y, 2, 3);
          else u8g2->drawPixel(x + 1, y + 1);
        }
      }
    }
  } else if (animStyle == 2) {
    float t = nowMs * 0.004f;
    for (int x = 0; x < 128; x += 2) {
      int y1 = 42 + (int)(9.0f * sinf(x * 0.065f + t));
      int y2 = 48 + (int)(6.0f * sinf(x * 0.09f - t * 1.3f));
      u8g2->drawDisc(x, y1, 1);
      u8g2->drawPixel(x, y2);
    }
  } else if (animStyle == 3) {
    float a = nowMs * 0.0022f, b = nowMs * 0.0014f;
    float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    static const int8_t v[8][3] = {{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const uint8_t e[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    int px[8], py[8];
    for (int k = 0; k < 8; k++) {
      float x1 = v[k][0] * ca - v[k][2] * sa;
      float z1 = v[k][0] * sa + v[k][2] * ca;
      float y2 = v[k][1] * cb - z1 * sb;
      float z2 = v[k][1] * sb + z1 * cb + 3.4f;
      px[k] = 64 + (int)(x1 * 48.0f / z2);
      py[k] = 39 + (int)(y2 * 48.0f / z2);
    }
    for (int k = 0; k < 12; k++) u8g2->drawLine(px[e[k][0]], py[e[k][0]], px[e[k][1]], py[e[k][1]]);
  } else if (animStyle == 4) {
    static float obsX = 132.0f;
    obsX -= dt * 44.0f;
    if (obsX < -10.0f) obsX = 136.0f;
    const int sx = 34;
    int jump = 0;
    float dObs = obsX - sx;
    if (dObs > -16.0f && dObs < 24.0f) jump = (int)(17.0f * sinf(((dObs + 16.0f) / 40.0f) * PI));
    int groundY = 58, hipY = groundY - 12 - jump, shY = hipY - 12, headY = shY - 6;
    u8g2->drawHLine(0, groundY, 128);
    if (obsX >= 0 && obsX < 124) u8g2->drawRBox((int)obsX, groundY - 9, 6, 9, 1);
    u8g2->drawCircle(sx + 1, headY, 4);
    u8g2->drawLine(sx, shY, sx - 1, hipY);
    float ph = nowMs * 0.015f;
    int armA = (int)(sinf(ph) * 7.0f);
    u8g2->drawLine(sx, shY + 2, sx + armA, shY + 8);
    u8g2->drawLine(sx, shY + 2, sx - armA, shY + 8);
    if (jump > 3) {
      u8g2->drawLine(sx - 1, hipY, sx + 5, hipY + 7);
      u8g2->drawLine(sx - 1, hipY, sx - 6, hipY + 7);
    } else {
      int legA = (int)(sinf(ph) * 8.0f);
      u8g2->drawLine(sx - 1, hipY, sx + legA, groundY - 1);
      u8g2->drawLine(sx - 1, hipY, sx - legA, groundY - 1);
    }
  } else if (animStyle == 5) {
    static float bx = 64, by = 38, vx = 42.0f, vy = 26.0f;
    bx += vx * dt; by += vy * dt;
    if (by < 16 || by > 60) { vy = -vy; by = constrain(by, 16.0f, 60.0f); }
    if (bx <= 9) { vx = fabsf(vx); bx = 9; }
    if (bx >= 118) { vx = -fabsf(vx); bx = 118; }
    int pL = constrain((int)by - 7, 15, 49);
    int pR = constrain((int)by - 7, 15, 49);
    for (int y = 15; y < 63; y += 4) u8g2->drawVLine(64, y, 2);
    u8g2->drawRBox(4, pL, 3, 14, 1);
    u8g2->drawRBox(121, pR, 3, 14, 1);
    u8g2->drawDisc((int)bx, (int)by, 2);
  } else {
    float t = nowMs * 0.005f;
    for (int x = 6; x < 122; x += 6) {
      float ph = x * 0.075f + t;
      int y1 = 38 + (int)(16.0f * sinf(ph));
      int y2 = 38 - (int)(16.0f * sinf(ph));
      if ((x / 6) % 2 == 0) u8g2->drawLine(x, y1, x, y2);
      u8g2->drawDisc(x, y1, (cosf(ph) > 0) ? 2 : 1);
      u8g2->drawDisc(x, y2, (cosf(ph) < 0) ? 2 : 1);
    }
  }
}

void ChaosOledStudioUsermod::drawSpectrumPage() {
  drawHeader(4, true);
  uint16_t len = max((uint16_t)1, strip.getLengthTotal());
  for (int b = 0; b < 24; b++) {
    uint16_t pxIdx = (uint16_t)(((uint32_t)b * len) / 24);
    uint32_t col = (bri > 0) ? strip.getPixelColor(pxIdx) : 0;
    int lvl = (int)(((col >> 16) & 0xFF) + ((col >> 8) & 0xFF) + (col & 0xFF)) / 3;
    int bh = constrain((int)map((long)lvl, 0, 255, 2, 32), 2, 32);
    u8g2->drawRBox(4 + b * 5, 48 - bh, 3, bh, 1);
  }
  u8g2->setFont(u8g2_font_5x7_tf);
  char fx[14], pbuf[24];
  getEffectName(fx, sizeof(fx));
  u8g2->drawStr(4, 60, fx);
  int pct = (bri > 0) ? (int)map((long)bri, 1, 255, 1, 100) : 0;
  snprintf(pbuf, sizeof(pbuf), "S%u %3d%%", effectSpeed, pct);
  u8g2->drawStr(76, 60, pbuf);
}

void ChaosOledStudioUsermod::drawQrPage() {
  String txt;
  if (WLED_CONNECTED) {
    IPAddress ip = Network.localIP();
    char url[32];
    snprintf(url, sizeof(url), "http://%u.%u.%u.%u/", ip[0], ip[1], ip[2], ip[3]);
    txt = String(url);
  } else {
    txt = String("WIFI:T:WPA;S:") + apSSID + ";P:" + apPass + ";;";
  }
  ensureQrCached(txt);

  u8g2->drawRBox(2, 2, 60, 60, 4);
  if (qrSize > 0) {
    int scale = (qrSize <= 29) ? 2 : 1;
    int box = qrSize * scale;
    int off = 2 + (60 - box) / 2;
    u8g2->setDrawColor(0);
    for (int y = 0; y < qrSize; y++) {
      for (int x = 0; x < qrSize; x++) {
        int idx = y * qrSize + x;
        if (qrBits[idx >> 3] & (1 << (idx & 7))) {
          u8g2->drawBox(off + x * scale, off + y * scale, scale, scale);
        }
      }
    }
    u8g2->setDrawColor(1);
  }

  drawDots(5);
  u8g2->setFont(u8g2_font_helvB10_tf);
  u8g2->drawStr(67, 25, WLED_CONNECTED ? "WLED" : "Join AP");
  u8g2->setFont(u8g2_font_5x7_tf);
  if (WLED_CONNECTED) {
    IPAddress ip = Network.localIP();
    char l1[16], l2[16];
    snprintf(l1, sizeof(l1), "%u.%u.", ip[0], ip[1]);
    snprintf(l2, sizeof(l2), "%u.%u", ip[2], ip[3]);
    u8g2->drawStr(67, 38, l1);
    u8g2->drawStr(67, 48, l2);
    u8g2->drawStr(67, 60, "Scan QR");
  } else {
    u8g2->drawStr(67, 38, apSSID);
    u8g2->drawStr(67, 48, apPass);
    u8g2->drawStr(67, 60, "4.3.2.1");
  }
}

void ChaosOledStudioUsermod::drawSettingsPage() {
  drawHeader(6, true);
  static const char* const kLabels[12] = {
    "OLED Bri", "LED Bri", "LED Pwr", "React", "AutoCyc", "Saver",
    "SvrType", "Invert", "Flip180", "Header", "Toasts", "ClockFace"
  };
  static const char* const reactN[4] = { "Normal", "WithLED", "Dim30s", "Off60s" };
  static const char* const svrN[4] = { "Mochi", "Faces", "Anim", "MixAnim" };
  int top = constrain((int)setIdx - 1, 0, 8);
  int pct = (bri > 0) ? (int)map((long)bri, 1, 255, 1, 100) : 0;

  u8g2->setFont(u8g2_font_5x7_tf);
  for (int r = 0; r < 4; r++) {
    int idx = top + r;
    int ry = 16 + r * 12;
    bool sel = (idx == setIdx);
    char val[14] = "";
    switch (idx) {
      case 0: snprintf(val, sizeof(val), "%d%%", (int)roundf(oledContrast * 100.0f / 255.0f)); break;
      case 1: snprintf(val, sizeof(val), "%d%%", pct); break;
      case 2: snprintf(val, sizeof(val), "%s", bri > 0 ? "ON" : "OFF"); break;
      case 3: snprintf(val, sizeof(val), "%s", reactN[oledReact]); break;
      case 4: if (autoCycleSec == 0) snprintf(val, sizeof(val), "Off"); else snprintf(val, sizeof(val), "%us", autoCycleSec); break;
      case 5: if (saverSec == 0) snprintf(val, sizeof(val), "Off"); else snprintf(val, sizeof(val), "%us", saverSec); break;
      case 6: snprintf(val, sizeof(val), "%s", svrN[saverKind]); break;
      case 7: snprintf(val, sizeof(val), "%s", oledInv ? "On" : "Off"); break;
      case 8: snprintf(val, sizeof(val), "%s", oledFlip ? "On" : "Off"); break;
      case 9: snprintf(val, sizeof(val), "%s", oledHdr ? "Show" : "Hide"); break;
      case 10: snprintf(val, sizeof(val), "%s", oledToasts ? "On" : "Off"); break;
      case 11: snprintf(val, sizeof(val), "#%u", watchFace + 1); break;
    }
    if (sel) {
      u8g2->drawRBox(2, ry, 120, 11, 2);
      u8g2->setDrawColor(0);
    }
    u8g2->drawStr(5, ry + 8, kLabels[idx]);
    int vw = u8g2->getStrWidth(val);
    u8g2->drawStr(119 - vw, ry + 8, val);
    if (sel) u8g2->setDrawColor(1);
  }
  u8g2->drawVLine(125, 16, 46);
  int thumbY = 16 + (setIdx * 36) / 11;
  u8g2->drawBox(124, thumbY, 3, 10);
}

void ChaosOledStudioUsermod::runAutomations(unsigned long nowMs) {
  if (pomoMode > 0 && (nowMs - pomoTickMs >= 1000UL)) {
    pomoTickMs = nowMs;
    if (pomoRem > 0) {
      pomoRem--;
    } else {
      Segment& seg = strip.getMainSegment();
      if (pomoMode == 1) {
        pomoMode = 2;
        pomoRem = 5 * 60;
        if (bri == 0) bri = 160;
        seg.setColor(0, RGBW32(0, 210, 255, 0));
        seg.setMode(FX_MODE_BREATH);
        showToast("Break 5m");
      } else {
        pomoMode = 1;
        pomoRem = 25 * 60;
        if (bri == 0) bri = 160;
        seg.setColor(0, RGBW32(255, 195, 120, 0));
        seg.setMode(FX_MODE_STATIC);
        showToast("Focus 25m");
      }
      stateUpdated(CALL_MODE_DIRECT_CHANGE);
    }
  }

  if (year(localTime) < 2023) return;
  int curMin = hour(localTime) * 60 + minute(localTime);
  if (curMin == lastSchedMin) return;
  lastSchedMin = curMin;

  if (srEn) {
    int wakeMin = (int)srH * 60 + (int)srM;
    int dur = constrain((int)srDur, 5, 45);
    int startMin = (wakeMin - dur + 1440) % 1440;
    int elapsed = (curMin - startMin + 1440) % 1440;
    if (elapsed >= 0 && elapsed <= dur) {
      float t = (float)elapsed / (float)dur;
      Segment& seg = strip.getMainSegment();
      seg.setMode(FX_MODE_STATIC);
      seg.setColor(0, RGBW32(255, (uint8_t)roundf(85.0f + 135.0f * t), (uint8_t)roundf(10.0f + 95.0f * t), 0));
      bri = (uint8_t)constrain((int)roundf(12.0f + t * 218.0f), 8, 255);
      stateUpdated(CALL_MODE_DIRECT_CHANGE);
    }
  }

  if (schEn) {
    int onMin = (int)schOnH * 60 + (int)schOnM;
    int offMin = (int)schOffH * 60 + (int)schOffM;
    if (curMin == onMin && bri == 0) {
      toggleOnOff();
      stateUpdated(CALL_MODE_DIRECT_CHANGE);
      showToast("Auto ON");
    } else if (curMin == offMin && bri > 0) {
      toggleOnOff();
      stateUpdated(CALL_MODE_DIRECT_CHANGE);
      showToast("Auto OFF");
    }
  }
}

void ChaosOledStudioUsermod::loop() {
  unsigned long tNow = millis();
  runAutomations(tNow);
  if (!enabled || otaBusy) return;
  if (!oledReady) initOledHardware();
  pollTouch();
  if (!oledReady || !u8g2) return;

  if (autoCycleSec > 0 && (tNow - lastCycleMs >= (unsigned long)autoCycleSec * 1000UL)) {
    lastCycleMs = tNow;
    stepPage(1);
  }

  bool wantSleep = ((oledReact == 1 && bri == 0 && oledPage != 6 && tNow >= petUntilMs) ||
                    (oledReact == 3 && (tNow - lastActivityMs >= 60000UL)));
  if (wantSleep != sleepOff) {
    sleepOff = wantSleep;
    u8g2->setPowerSave(sleepOff ? 1 : 0);
  }
  if (sleepOff) return;

  bool wantDim = (oledReact == 2 && (tNow - lastActivityMs >= 30000UL));
  if (wantDim != dimmed) {
    dimmed = wantDim;
    u8g2->setContrast(dimmed ? 8 : oledContrast);
  }

  bool wantSaver = (saverSec > 0) && (tNow - lastActivityMs >= (unsigned long)saverSec * 1000UL);
  if (wantSaver != saverActive) saverActive = wantSaver;

  if (petPopup && tNow >= petUntilMs) petPopup = false;

  unsigned long minInterval = (saverActive || (tNow < petUntilMs) || (oledPage >= 2 && oledPage <= 4)) ? 45UL : 220UL;
  if (tNow - lastFrameMs < minInterval) return;
  lastFrameMs = tNow;

  u8g2->clearBuffer();
  u8g2->setDrawColor(1);

  if (petPopup && tNow < petUntilMs) {
    uint8_t saved = buddyFace;
    buddyFace = 0;
    drawBuddyFacePage(tNow);
    buddyFace = saved;
  } else if (saverActive) {
    if (saverKind == 0) {
      uint8_t saved = buddyFace; buddyFace = 0; drawBuddyFacePage(tNow); buddyFace = saved;
    } else if (saverKind == 1) {
      drawBuddyFacePage(tNow);
    } else if (saverKind == 2) {
      drawAnimPage(tNow);
    } else {
      uint8_t saved = animStyle; animStyle = (uint8_t)((tNow / 15000UL) % 7);
      drawAnimPage(tNow); animStyle = saved;
    }
  } else {
    switch (oledPage) {
      case 0: drawCardPage(tNow); break;
      case 1: drawWatchfacePage(tNow); break;
      case 2: drawBuddyFacePage(tNow); break;
      case 3: drawAnimPage(tNow); break;
      case 4: drawSpectrumPage(); break;
      case 5: drawQrPage(); break;
      default: drawSettingsPage(); break;
    }
  }

  // Toast overlay pill
  if (oledToasts && tNow < toastUntilMs && toastText[0]) {
    u8g2->setFont(u8g2_font_5x7_tf);
    int tw = u8g2->getStrWidth(toastText);
    int bw = min(122, tw + 10);
    int bx = (128 - bw) / 2;
    u8g2->setDrawColor(0);
    u8g2->drawRBox(bx - 1, 49, bw + 2, 14, 4);
    u8g2->setDrawColor(1);
    u8g2->drawRBox(bx, 50, bw, 12, 3);
    u8g2->setDrawColor(0);
    u8g2->drawStr(bx + (bw - tw) / 2, 59, toastText);
    u8g2->setDrawColor(1);
  }

  u8g2->sendBuffer();
}

void ChaosOledStudioUsermod::addToJsonInfo(JsonObject& root) {
  JsonObject user = root[F("u")];
  if (user.isNull()) user = root.createNestedObject(F("u"));
  JsonArray info = user.createNestedArray(F("Chaos OLED"));
  info.add(oledReady ? F("Active") : F("Not found"));
}

void ChaosOledStudioUsermod::addToJsonState(JsonObject& root) {
  JsonObject co = root.createNestedObject(FPSTR(_name));
  co[F("ok")] = oledReady;
  co[F("page")] = oledPage;
  co[F("mask")] = oledMask;
  co[F("wf")] = watchFace;
  co[F("bf")] = buddyFace;
  co[F("as")] = animStyle;
  co[F("con")] = oledContrast;
  co[F("react")] = oledReact;
  co[F("cycle")] = autoCycleSec;
  co[F("saver")] = saverSec;
  co[F("svrKind")] = saverKind;
  co[F("hdr")] = oledHdr;
  co[F("toast")] = oledToasts;
  co[F("flip")] = oledFlip;
  co[F("inv")] = oledInv;
  co[F("b1s")] = btn1Short;
  co[F("b1d")] = btn1Double;
  co[F("b1l")] = btn1Long;
  co[F("b2s")] = btn2Short;
  co[F("b2d")] = btn2Double;
  co[F("b2l")] = btn2Long;
  co[F("bcmb")] = btnCombo;
  co[F("tPin")] = touchPin;
  co[F("t1")] = touchTap1;
  co[F("t2")] = touchTap2;
  co[F("tl")] = touchHold;
  co[F("monS")] = monS;
  co[F("monE")] = monE;
  co[F("monFlip")] = monFlip;
  co[F("ambZ")] = ambZ;
  co[F("ambBgM")] = ambBgM;
  co[F("ambBgR")] = ambBgR;
  co[F("ambBgG")] = ambBgG;
  co[F("ambBgB")] = ambBgB;
  co[F("ambBgBri")] = ambBgBri;
  co[F("ambSm")] = ambSm;
  co[F("ambBst")] = ambBst;
  co[F("ambAlw")] = ambAlw;
  co[F("srEn")] = srEn;
  co[F("srH")] = srH;
  co[F("srM")] = srM;
  co[F("srDur")] = srDur;
  co[F("schEn")] = schEn;
  co[F("schOnH")] = schOnH;
  co[F("schOnM")] = schOnM;
  co[F("schOffH")] = schOffH;
  co[F("schOffM")] = schOffM;
  co[F("pomoMode")] = pomoMode;
  co[F("pomoRem")] = pomoRem;
}

void ChaosOledStudioUsermod::readFromJsonState(JsonObject& root) {
  JsonObject co = root[FPSTR(_name)];
  if (co.isNull()) return;
  bool hwDirty = false;
  if (!co[F("page")].isNull())    { oledPage = constrain(co[F("page")].as<int>(), 0, CHAOS_OLED_PAGES - 1); wakeFromActivity(); }
  if (!co[F("mask")].isNull())    { uint8_t m = co[F("mask")].as<int>() & 0x7F; if (m) oledMask = m; wakeFromActivity(); }
  if (!co[F("wf")].isNull())      { watchFace = constrain(co[F("wf")].as<int>(), 0, 5); wakeFromActivity(); }
  if (!co[F("bf")].isNull())      { buddyFace = constrain(co[F("bf")].as<int>(), 0, 4); wakeFromActivity(); }
  if (!co[F("as")].isNull())      { animStyle = constrain(co[F("as")].as<int>(), 0, 6); wakeFromActivity(); }
  if (!co[F("con")].isNull())     { oledContrast = constrain(co[F("con")].as<int>(), 10, 255); hwDirty = true; wakeFromActivity(); }
  if (!co[F("react")].isNull())   { oledReact = constrain(co[F("react")].as<int>(), 0, 3); wakeFromActivity(); }
  if (!co[F("cycle")].isNull())   { autoCycleSec = (uint16_t)constrain(co[F("cycle")].as<int>(), 0, 3600); lastCycleMs = millis(); }
  if (!co[F("saver")].isNull())   { saverSec = (uint16_t)constrain(co[F("saver")].as<int>(), 0, 3600); }
  if (!co[F("svrKind")].isNull()) { saverKind = constrain(co[F("svrKind")].as<int>(), 0, 3); }
  if (!co[F("hdr")].isNull())     { oledHdr = co[F("hdr")].as<bool>(); }
  if (!co[F("toast")].isNull())   { oledToasts = co[F("toast")].as<bool>(); }
  if (!co[F("flip")].isNull())    { oledFlip = co[F("flip")].as<bool>(); hwDirty = true; }
  if (!co[F("inv")].isNull())     { oledInv = co[F("inv")].as<bool>(); hwDirty = true; }
  if (!co[F("pet")].isNull() && co[F("pet")].as<bool>()) triggerPet(1400, true);
  if (hwDirty && initDone) applyHardwareSettings();

  if (!co[F("b1s")].isNull())  btn1Short = constrain(co[F("b1s")].as<int>(), 0, 13);
  if (!co[F("b1d")].isNull())  btn1Double = constrain(co[F("b1d")].as<int>(), 0, 13);
  if (!co[F("b1l")].isNull())  btn1Long = constrain(co[F("b1l")].as<int>(), 0, 13);
  if (!co[F("b2s")].isNull())  btn2Short = constrain(co[F("b2s")].as<int>(), 0, 13);
  if (!co[F("b2d")].isNull())  btn2Double = constrain(co[F("b2d")].as<int>(), 0, 13);
  if (!co[F("b2l")].isNull())  btn2Long = constrain(co[F("b2l")].as<int>(), 0, 13);
  if (!co[F("bcmb")].isNull()) btnCombo = constrain(co[F("bcmb")].as<int>(), 0, 13);
  if (!co[F("tPin")].isNull()) touchPin = constrain(co[F("tPin")].as<int>(), -1, 39);
  if (!co[F("t1")].isNull())   touchTap1 = constrain(co[F("t1")].as<int>(), 0, 4);
  if (!co[F("t2")].isNull())   touchTap2 = constrain(co[F("t2")].as<int>(), 0, 4);
  if (!co[F("tl")].isNull())   touchHold = constrain(co[F("tl")].as<int>(), 0, 3);

  if (!co[F("monS")].isNull())     monS = (uint16_t)constrain(co[F("monS")].as<int>(), 1, 300);
  if (!co[F("monE")].isNull())     monE = (uint16_t)constrain(co[F("monE")].as<int>(), (int)monS, 300);
  if (!co[F("monFlip")].isNull())  monFlip = co[F("monFlip")].as<bool>();
  if (!co[F("ambZ")].isNull())     ambZ = constrain(co[F("ambZ")].as<int>(), 1, 5);
  if (!co[F("ambBgM")].isNull())   ambBgM = constrain(co[F("ambBgM")].as<int>(), 0, 3);
  if (!co[F("ambBgR")].isNull())   ambBgR = constrain(co[F("ambBgR")].as<int>(), 0, 255);
  if (!co[F("ambBgG")].isNull())   ambBgG = constrain(co[F("ambBgG")].as<int>(), 0, 255);
  if (!co[F("ambBgB")].isNull())   ambBgB = constrain(co[F("ambBgB")].as<int>(), 0, 255);
  if (!co[F("ambBgBri")].isNull()) ambBgBri = constrain(co[F("ambBgBri")].as<int>(), 5, 100);
  if (!co[F("ambSm")].isNull())    ambSm = constrain(co[F("ambSm")].as<int>(), 0, 88);
  if (!co[F("ambBst")].isNull())   ambBst = constrain(co[F("ambBst")].as<int>(), 100, 200);
  if (!co[F("ambAlw")].isNull())   ambAlw = constrain(co[F("ambAlw")].as<int>(), 0, 2);

  if (!co[F("srEn")].isNull())    srEn = co[F("srEn")].as<bool>();
  if (!co[F("srH")].isNull())     srH = constrain(co[F("srH")].as<int>(), 0, 23);
  if (!co[F("srM")].isNull())     srM = constrain(co[F("srM")].as<int>(), 0, 59);
  if (!co[F("srDur")].isNull())   srDur = constrain(co[F("srDur")].as<int>(), 5, 45);
  if (!co[F("schEn")].isNull())   schEn = co[F("schEn")].as<bool>();
  if (!co[F("schOnH")].isNull())  schOnH = constrain(co[F("schOnH")].as<int>(), 0, 23);
  if (!co[F("schOnM")].isNull())  schOnM = constrain(co[F("schOnM")].as<int>(), 0, 59);
  if (!co[F("schOffH")].isNull()) schOffH = constrain(co[F("schOffH")].as<int>(), 0, 23);
  if (!co[F("schOffM")].isNull()) schOffM = constrain(co[F("schOffM")].as<int>(), 0, 59);

  if (!co[F("pomo")].isNull()) {
    bool en = co[F("pomo")].as<int>() > 0;
    if (en) {
      pomoMode = 1;
      pomoRem = 25 * 60;
      pomoTickMs = millis();
      Segment& seg = strip.getMainSegment();
      if (bri == 0) bri = 160;
      seg.setColor(0, RGBW32(255, 195, 120, 0));
      seg.setMode(FX_MODE_STATIC);
      stateUpdated(CALL_MODE_DIRECT_CHANGE);
      showToast("Focus 25m");
    } else {
      pomoMode = 0;
      pomoRem = 0;
      showToast("Focus Off");
    }
  }

  if (!co[F("save")].isNull() && co[F("save")].as<bool>()) {
    configNeedsWrite = true;
  }
}

void ChaosOledStudioUsermod::addToConfig(JsonObject& root) {
  JsonObject top = root.createNestedObject(FPSTR(_name));
  top[FPSTR(_enabled)] = enabled;
  top[F("displayType")] = displayType;
  top[F("oledBrightness")] = oledContrast;
  top[F("flip180")] = oledFlip;
  top[F("invert")] = oledInv;
  top[F("topHeader")] = oledHdr;
  top[F("toasts")] = oledToasts;
  top[F("reactMode")] = oledReact;
  top[F("page")] = oledPage;
  top[F("pageMask")] = oledMask;
  top[F("watchFace")] = watchFace;
  top[F("buddyFace")] = buddyFace;
  top[F("animStyle")] = animStyle;
  top[F("autoCycleSec")] = autoCycleSec;
  top[F("saverSec")] = saverSec;
  top[F("saverKind")] = saverKind;
  top[F("btnLeft1x")] = btn1Short;
  top[F("btnLeft2x")] = btn1Double;
  top[F("btnLeftHold")] = btn1Long;
  top[F("btnRight1x")] = btn2Short;
  top[F("btnRight2x")] = btn2Double;
  top[F("btnRightHold")] = btn2Long;
  top[F("btnCombo")] = btnCombo;
  top[F("touchPin")] = touchPin;
  top[F("touchTap1")] = touchTap1;
  top[F("touchTap2")] = touchTap2;
  top[F("touchHold")] = touchHold;
  top[F("monS")] = monS;
  top[F("monE")] = monE;
  top[F("monFlip")] = monFlip;
  top[F("ambZ")] = ambZ;
  top[F("ambBgM")] = ambBgM;
  top[F("ambBgR")] = ambBgR;
  top[F("ambBgG")] = ambBgG;
  top[F("ambBgB")] = ambBgB;
  top[F("ambBgBri")] = ambBgBri;
  top[F("ambSm")] = ambSm;
  top[F("ambBst")] = ambBst;
  top[F("ambAlw")] = ambAlw;
  top[F("srEn")] = srEn;
  top[F("srH")] = srH;
  top[F("srM")] = srM;
  top[F("srDur")] = srDur;
  top[F("schEn")] = schEn;
  top[F("schOnH")] = schOnH;
  top[F("schOnM")] = schOnM;
  top[F("schOffH")] = schOffH;
  top[F("schOffM")] = schOffM;
}

bool ChaosOledStudioUsermod::readFromConfig(JsonObject& root) {
  JsonObject top = root[FPSTR(_name)];
  bool complete = !top.isNull();
  complete &= getJsonValue(top[FPSTR(_enabled)], enabled, true);
  complete &= getJsonValue(top[F("displayType")], displayType, 0);
  complete &= getJsonValue(top[F("oledBrightness")], oledContrast, 200);
  complete &= getJsonValue(top[F("flip180")], oledFlip, false);
  complete &= getJsonValue(top[F("invert")], oledInv, false);
  complete &= getJsonValue(top[F("topHeader")], oledHdr, true);
  complete &= getJsonValue(top[F("toasts")], oledToasts, true);
  complete &= getJsonValue(top[F("reactMode")], oledReact, 0);
  complete &= getJsonValue(top[F("page")], oledPage, 0);
  complete &= getJsonValue(top[F("pageMask")], oledMask, (uint8_t)0x7F);
  if ((oledMask & 0x7F) == 0) oledMask = 0x7F;
  complete &= getJsonValue(top[F("watchFace")], watchFace, 0);
  complete &= getJsonValue(top[F("buddyFace")], buddyFace, 0);
  complete &= getJsonValue(top[F("animStyle")], animStyle, 0);
  complete &= getJsonValue(top[F("autoCycleSec")], autoCycleSec, 0);
  complete &= getJsonValue(top[F("saverSec")], saverSec, 20);
  complete &= getJsonValue(top[F("saverKind")], saverKind, 0);
  complete &= getJsonValue(top[F("btnLeft1x")], btn1Short, 12);
  complete &= getJsonValue(top[F("btnLeft2x")], btn1Double, 1);
  complete &= getJsonValue(top[F("btnLeftHold")], btn1Long, 8);
  complete &= getJsonValue(top[F("btnRight1x")], btn2Short, 4);
  complete &= getJsonValue(top[F("btnRight2x")], btn2Double, 2);
  complete &= getJsonValue(top[F("btnRightHold")], btn2Long, 9);
  complete &= getJsonValue(top[F("btnCombo")], btnCombo, 3);
  complete &= getJsonValue(top[F("touchPin")], touchPin, -1);
  complete &= getJsonValue(top[F("touchTap1")], touchTap1, 0);
  complete &= getJsonValue(top[F("touchTap2")], touchTap2, 0);
  complete &= getJsonValue(top[F("touchHold")], touchHold, 0);
  complete &= getJsonValue(top[F("monS")], monS, (uint16_t)1);
  complete &= getJsonValue(top[F("monE")], monE, (uint16_t)36);
  complete &= getJsonValue(top[F("monFlip")], monFlip, false);
  complete &= getJsonValue(top[F("ambZ")], ambZ, (uint8_t)3);
  complete &= getJsonValue(top[F("ambBgM")], ambBgM, (uint8_t)0);
  complete &= getJsonValue(top[F("ambBgR")], ambBgR, (uint8_t)255);
  complete &= getJsonValue(top[F("ambBgG")], ambBgG, (uint8_t)165);
  complete &= getJsonValue(top[F("ambBgB")], ambBgB, (uint8_t)80);
  complete &= getJsonValue(top[F("ambBgBri")], ambBgBri, (uint8_t)75);
  complete &= getJsonValue(top[F("ambSm")], ambSm, (uint8_t)45);
  complete &= getJsonValue(top[F("ambBst")], ambBst, (uint8_t)135);
  complete &= getJsonValue(top[F("ambAlw")], ambAlw, (uint8_t)0);
  complete &= getJsonValue(top[F("srEn")], srEn, false);
  complete &= getJsonValue(top[F("srH")], srH, (uint8_t)7);
  complete &= getJsonValue(top[F("srM")], srM, (uint8_t)0);
  complete &= getJsonValue(top[F("srDur")], srDur, (uint8_t)15);
  complete &= getJsonValue(top[F("schEn")], schEn, false);
  complete &= getJsonValue(top[F("schOnH")], schOnH, (uint8_t)18);
  complete &= getJsonValue(top[F("schOnM")], schOnM, (uint8_t)30);
  complete &= getJsonValue(top[F("schOffH")], schOffH, (uint8_t)23);
  complete &= getJsonValue(top[F("schOffM")], schOffM, (uint8_t)30);

  if (initDone) applyHardwareSettings();
  return complete;
}

void ChaosOledStudioUsermod::appendConfigData(Print& settingsScript) {
  static const char* const acts[14] = {
    "Off", "Prev OLED Page", "Next OLED Page", "Power ON/OFF", "Next Effect",
    "Next Palette/Style", "Cycle Preset", "Pet Mochi", "Dim Down", "Brighten Up",
    "Open Setup Page", "Nightlight", "Prev Effect", "Smart Bri/Dim"
  };
  static const char* const btnKeys[7] = {
    "btnLeft1x", "btnLeft2x", "btnLeftHold", "btnRight1x", "btnRight2x", "btnRightHold", "btnCombo"
  };
  for (int k = 0; k < 7; k++) {
    settingsScript.printf("dd=addDropdown('ChaosOLED','%s');", btnKeys[k]);
    for (int a = 0; a < 14; a++) {
      settingsScript.printf("addOption(dd,'%s',%d);", acts[a], a);
    }
  }
  settingsScript.print(F("dd=addDropdown('ChaosOLED','displayType');addOption(dd,'SH1106 128x64',0);addOption(dd,'SSD1306 128x64',1);"));
  settingsScript.print(F("dd=addDropdown('ChaosOLED','buddyFace');addOption(dd,'Mochi Cute',0);addOption(dd,'Cyber Visor',1);addOption(dd,'Wink',2);addOption(dd,'Retro Bot',3);addOption(dd,'Kitty',4);"));
  settingsScript.print(F("dd=addDropdown('ChaosOLED','page');addOption(dd,'Card',0);addOption(dd,'Clock',1);addOption(dd,'Mochi/Face',2);addOption(dd,'Animation',3);addOption(dd,'Spectrum',4);addOption(dd,'QR',5);addOption(dd,'Setup',6);"));
}

static ChaosOledStudioUsermod chaos_oled_studio;
REGISTER_USERMOD(chaos_oled_studio);
