#pragma once
#include <Preferences.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "state.h"

// Global display pointer (allocated dynamically so SSD1306/SH1106 can switch via config)
extern U8G2* u8g2;

namespace StorageCfg {

inline void load() {
  Preferences prefs;
  prefs.begin("deskhud", true);
  hwCfg.sdaPin          = prefs.getChar("sda", DEFAULT_OLED_SDA);
  hwCfg.sclPin          = prefs.getChar("scl", DEFAULT_OLED_SCL);
  hwCfg.touchPin        = prefs.getChar("touch", DEFAULT_TOUCH_PIN);
  hwCfg.btnPin          = prefs.getChar("btn", DEFAULT_BTN_PIN);
  hwCfg.touchActiveHigh = prefs.getBool("t_hi", true);
  hwCfg.isSh1106        = prefs.getBool("sh1106", DEFAULT_OLED_IS_SH1106);
  hwCfg.contrast        = prefs.getUChar("contrast", 220);
  hwCfg.idleSaverSec    = prefs.getUShort("idle_s", DEFAULT_IDLE_SAVR_SEC);
  hwCfg.wifiSsid        = prefs.getString("ssid", "");
  hwCfg.wifiPass        = prefs.getString("pass", "");

  uint8_t savedSaver    = prefs.getUChar("saver", SAVER_CYBER_CAT);
  if (savedSaver < SAVER_COUNT) hudState.saverMode = (SaverMode)savedSaver;

  uint8_t savedPage     = prefs.getUChar("page", PAGE_MEDIA);
  if (savedPage < PAGE_COUNT) hudState.currentPage = (HudPage)savedPage;
  prefs.end();
}

inline void saveHardware() {
  Preferences prefs;
  prefs.begin("deskhud", false);
  prefs.putChar("sda", hwCfg.sdaPin);
  prefs.putChar("scl", hwCfg.sclPin);
  prefs.putChar("touch", hwCfg.touchPin);
  prefs.putChar("btn", hwCfg.btnPin);
  prefs.putBool("t_hi", hwCfg.touchActiveHigh);
  prefs.putBool("sh1106", hwCfg.isSh1106);
  prefs.putUChar("contrast", hwCfg.contrast);
  prefs.putUShort("idle_s", hwCfg.idleSaverSec);
  prefs.end();
}

inline void saveWifi(const String& ssid, const String& pass) {
  hwCfg.wifiSsid = ssid;
  hwCfg.wifiPass = pass;
  Preferences prefs;
  prefs.begin("deskhud", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}

inline void saveUiPrefs() {
  Preferences prefs;
  prefs.begin("deskhud", false);
  prefs.putUChar("saver", (uint8_t)hudState.saverMode);
  prefs.putUChar("page", (uint8_t)hudState.currentPage);
  prefs.end();
}

// Safe, non-blocking open-drain I2C ACK check (never locks up ESP32 HW I2C)
inline bool swI2cAck(int8_t sda, int8_t scl, uint8_t addr) {
  if (sda == scl || sda < 0 || scl < 0) return false;
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, INPUT_PULLUP);
  delayMicroseconds(10);
  // Both idle lines must be pulled HIGH (either external pull-ups or internal)
  if (digitalRead(sda) == LOW || digitalRead(scl) == LOW) {
    pinMode(sda, INPUT);
    pinMode(scl, INPUT);
    return false;
  }

  auto sdaLow = [sda]() { pinMode(sda, OUTPUT); digitalWrite(sda, LOW); };
  auto sdaHi  = [sda]() { pinMode(sda, INPUT_PULLUP); };
  auto sclLow = [scl]() { pinMode(scl, OUTPUT); digitalWrite(scl, LOW); };
  auto sclHi  = [scl]() { pinMode(scl, INPUT_PULLUP); };

  // START
  sdaLow(); delayMicroseconds(5);
  sclLow(); delayMicroseconds(5);

  // Send 7-bit addr + W(0)
  uint8_t byteVal = (addr << 1);
  for (int i = 7; i >= 0; i--) {
    if ((byteVal >> i) & 1) sdaHi(); else sdaLow();
    delayMicroseconds(4);
    sclHi(); delayMicroseconds(5);
    sclLow(); delayMicroseconds(4);
  }

  // 9th clock: read ACK (LOW = device present)
  sdaHi();
  delayMicroseconds(4);
  sclHi();
  delayMicroseconds(5);
  bool ack = (digitalRead(sda) == LOW);
  sclLow();
  delayMicroseconds(4);

  // STOP
  sdaLow(); delayMicroseconds(4);
  sclHi(); delayMicroseconds(4);
  sdaHi();

  pinMode(sda, INPUT);
  pinMode(scl, INPUT);
  return ack;
}

inline bool probeI2cOled(int8_t sda, int8_t scl, uint8_t& foundAddr) {
  for (uint8_t addr : { (uint8_t)0x3C, (uint8_t)0x3D }) {
    if (swI2cAck(sda, scl, addr)) {
      foundAddr = addr;
      return true;
    }
  }
  return false;
}

inline bool initDisplay() {
  uint8_t addr = OLED_I2C_ADDR;
  bool found = probeI2cOled(hwCfg.sdaPin, hwCfg.sclPin, addr);

  // Fast safe scan across common pairs first, then all safe ESP32-C3 GPIOs
  if (!found) {
    struct PinPair { int8_t sda; int8_t scl; };
    const PinPair candidates[] = {
      {4, 5}, {5, 4}, {8, 9}, {9, 8}, {5, 6}, {6, 5},
      {6, 7}, {7, 6}, {2, 3}, {3, 2}, {0, 1}, {1, 0},
      {20, 21}, {21, 20}, {8, 10}, {10, 8}, {7, 8}, {8, 7}
    };
    for (const auto& p : candidates) {
      if (p.sda == hwCfg.sdaPin && p.scl == hwCfg.sclPin) continue;
      if (probeI2cOled(p.sda, p.scl, addr)) {
        hwCfg.sdaPin = p.sda;
        hwCfg.sclPin = p.scl;
        found = true;
        break;
      }
    }
  }

  if (!found) {
    const int8_t gpios[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 20, 21};
    for (int8_t sda : gpios) {
      for (int8_t scl : gpios) {
        if (sda == scl) continue;
        if (probeI2cOled(sda, scl, addr)) {
          hwCfg.sdaPin = sda;
          hwCfg.sclPin = scl;
          found = true;
          break;
        }
      }
      if (found) break;
    }
  }

  if (found) {
    Serial.printf("{\"info\":\"OLED detected\",\"sda\":%d,\"scl\":%d,\"addr\":\"0x%02X\"}\n",
                  hwCfg.sdaPin, hwCfg.sclPin, addr);
  } else {
    Serial.println("{\"warn\":\"No I2C OLED found on C3 GPIOs\"}");
  }

  if (u8g2) {
    delete u8g2;
    u8g2 = nullptr;
  }

  if (hwCfg.isSh1106) {
    u8g2 = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, hwCfg.sclPin, hwCfg.sdaPin);
  } else {
    u8g2 = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE, hwCfg.sclPin, hwCfg.sdaPin);
  }

  if (found) {
    u8g2->setI2CAddress(addr << 1);
  }
  u8g2->begin();
  Wire.setClock(400000);
  u8g2->setContrast(hwCfg.contrast);
  u8g2->setFontMode(1);
  u8g2->setDrawColor(1);
  hudState.oledOk = found;
  hudState.oledAddr = addr;
  return found;
}

} // namespace StorageCfg
