#pragma once
#include "config.h"

// ====================================================================
// HARDWARE BUTTON ENGINE — 3-BUTTON NAV + TOUCH + BLE MODE SWITCHER
// ====================================================================

struct DebouncedButton {
  int pin;
  bool activeLow;
  bool lastReading;
  unsigned long lastDebounceTime;
  bool isPressed;
  bool justPressed;
  bool justReleased;
  unsigned long pressStartTime;
  bool longPressHandled;
  unsigned long lastRepeatTime;
  uint16_t repeatCount;
  bool allowAutoRepeat;
};

static DebouncedButton dBtnLeft   = { BTN_NAV_LEFT,   true,  HIGH, 0, false, false, false, 0, false, 0, 0, true };
static DebouncedButton dBtnRight  = { BTN_NAV_RIGHT,  true,  HIGH, 0, false, false, false, 0, false, 0, 0, true };
static DebouncedButton dBtnSelect = { BTN_NAV_SELECT, true,  HIGH, 0, false, false, false, 0, false, 0, 0, true };
static DebouncedButton dBtnBle    = { BTN_BLE_MODE,   true,  HIGH, 0, false, false, false, 0, false, 0, 0, true };
static DebouncedButton dBtnTouch  = { TOUCH_PIN,      false, LOW,  0, false, false, false, 0, false, 0, 0, false };
static DebouncedButton dBtnBoot   = { BTN_BOOT,       true,  HIGH, 0, false, false, false, 0, false, 0, 0, true };

inline void updateDebounce(DebouncedButton &btn, unsigned long now) {
  btn.justPressed = false;
  btn.justReleased = false;
  if (btn.pin < 0) return;

  bool rawPressed = (digitalRead(btn.pin) == (btn.activeLow ? LOW : HIGH));
  if (rawPressed != btn.lastReading) {
    btn.lastDebounceTime = now;
    btn.lastReading = rawPressed;
  }

  if ((now - btn.lastDebounceTime) > 30) {
    if (rawPressed != btn.isPressed) {
      btn.isPressed = rawPressed;
      if (btn.isPressed) {
        btn.justPressed = true;
        btn.pressStartTime = now;
        btn.lastRepeatTime = now;
        btn.repeatCount = 0;
        btn.longPressHandled = false;
      } else {
        btn.justReleased = true;
        btn.repeatCount = 0;
      }
    }
  }

  // --- AUTO-REPEAT (HOLD TO REGISTER MULTIPLE CLICKS REPEATEDLY) ---
  if (btn.allowAutoRepeat && btn.isPressed) {
    unsigned long heldTime = now - btn.pressStartTime;
    // Initial delay before auto-repeat kicks in (280ms)
    const unsigned long initialDelay = 280;

    // Dynamic repeat interval:
    // - High-speed in Arcade Games (80ms) for ultra-fluid paddle/ship movement & turbo fire
    // - Measured for BLE Mode button outside games (260ms)
    // - Smooth in Menus, Brightness & Volume (120ms)
    unsigned long repeatInterval = 120;
    if (osState == OS_STATE_APP && carouselIndex == APP_GAMES) {
      repeatInterval = 80;
    } else if (btn.pin == hwPins.btnBle && osState != OS_STATE_APP) {
      repeatInterval = 260;
    }

    if (heldTime >= initialDelay) {
      if ((now - btn.lastRepeatTime) >= repeatInterval) {
        btn.justPressed = true;
        btn.lastRepeatTime = now;
        btn.repeatCount++;
      }
    }
  }
}

inline void setupButtons() {
  dBtnLeft.pin   = hwPins.btnLeft;
  dBtnRight.pin  = hwPins.btnRight;
  dBtnSelect.pin = hwPins.btnSelect;
  dBtnBle.pin    = hwPins.btnBle;
  dBtnTouch.pin  = hwPins.touchPin;
  dBtnBoot.pin   = BTN_BOOT;

  if (hwPins.btnLeft >= 0)   pinMode(hwPins.btnLeft, INPUT_PULLUP);
  if (hwPins.btnRight >= 0)  pinMode(hwPins.btnRight, INPUT_PULLUP);
  if (hwPins.btnSelect >= 0) pinMode(hwPins.btnSelect, INPUT_PULLUP);
  if (hwPins.btnBle >= 0)    pinMode(hwPins.btnBle, INPUT_PULLUP);
  if (BTN_BOOT >= 0)         pinMode(BTN_BOOT, INPUT_PULLUP);

  // Capacitive Touch Module (TTP223): Pull-down or standard Input
  if (hwPins.touchPin >= 0)  pinMode(hwPins.touchPin, INPUT_PULLDOWN);

  Serial.printf("[INPUTS] 3-Button Nav + Touch Initialized!\n");
  Serial.printf("         LEFT: IO%d, SELECT: IO%d, RIGHT: IO%d\n", hwPins.btnLeft, hwPins.btnSelect, hwPins.btnRight);
  Serial.printf("         BLE MODE: IO%d, TOUCH: IO%d, BOOT: IO%d\n", hwPins.btnBle, hwPins.touchPin, BTN_BOOT);
}

// ------------------------------------------------------------------
// RELIABLE ASYNCHRONOUS BLE HID EVENT DISPATCHER
// Prevents host OS from discarding instant keyup pulses
// ------------------------------------------------------------------
static unsigned long bleKeyReleaseTime = 0;
static bool bleHasPendingRelease = false;

inline void sendBleMediaKey(const MediaKeyReport& key) {
  if (serviceBle && bleKeyboard.isConnected()) {
    bleKeyboard.press(key);
    bleHasPendingRelease = true;
    bleKeyReleaseTime = millis() + 50; // Hold for 50ms across BLE connection intervals
    triggerRgbFlash(0, 180, 255, 100);
  }
}

inline void sendBleKeyboardKey(uint8_t key, uint8_t modifiers) {
  if (serviceBle && bleKeyboard.isConnected()) {
    if (modifiers & 1) bleKeyboard.press(KEY_LEFT_CTRL);
    if (modifiers & 2) bleKeyboard.press(KEY_LEFT_SHIFT);
    if (modifiers & 4) bleKeyboard.press(KEY_LEFT_ALT);
    bleKeyboard.press(key);
    bleHasPendingRelease = true;
    bleKeyReleaseTime = millis() + 50;
    triggerRgbFlash(0, 180, 255, 100);
  }
}

// Settings menu selection index
extern int settingsSelectIdx;

inline void handleButtons() {
  unsigned long now = millis();

  updateDebounce(dBtnLeft, now);
  updateDebounce(dBtnRight, now);
  updateDebounce(dBtnSelect, now);
  updateDebounce(dBtnBle, now);
  updateDebounce(dBtnTouch, now);
  updateDebounce(dBtnBoot, now);

  // Treat BOOT button as alternate SELECT
  bool selectPressed = dBtnSelect.justPressed || dBtnBoot.justPressed;

  // Wake display on any button interaction
  if (dBtnLeft.justPressed || dBtnRight.justPressed || selectPressed ||
      dBtnBle.justPressed || dBtnTouch.justPressed) {
    registerPresence(now);
  }

  // Non-blocking BLE HID Macro Key Release Timer
  if (bleHasPendingRelease && now >= bleKeyReleaseTime) {
    if (bleKeyboard.isConnected()) bleKeyboard.releaseAll();
    bleKeyReleaseTime = 0;
    bleHasPendingRelease = false;
  }

  // ------------------------------------------------------------------
  // 1. GLOBAL DEDICATED BUTTONS
  // ------------------------------------------------------------------

  // Exit OLED QR Screen on any physical button / touch press
  if (oledMode == OLED_MODE_QR_WEB || oledMode == OLED_MODE_QR_WIFI) {
    if (dBtnLeft.justPressed || dBtnRight.justPressed || dBtnSelect.justPressed || dBtnBoot.justPressed || dBtnTouch.justPressed || dBtnBle.justPressed) {
      oledMode = OLED_MODE_MUSIC;
      soundPlayBack();
      triggerOSD("EXIT QR", 800);
      return;
    }
  }

  // BLE Mode Button (Cycles Media Dial -> Wireless Mouse -> Keyboard Macros)
  if (dBtnBle.justPressed && !(osState == OS_STATE_APP && carouselIndex == APP_GAMES)) {
    bleMode = (bleMode + 1) % NUM_BLE_MODES;
    markSettingsDirty();
    soundPlayModeSwitch();
    if (bleMode == BLE_MODE_MEDIA) triggerOSD("BLE: MEDIA DIAL", 1200);
    else if (bleMode == BLE_MODE_MOUSE) triggerOSD("BLE: MOUSE MODE", 1200);
    else triggerOSD("BLE: KEYBOARD", 1200);
    Serial.printf("[BLE] Mode switched to %d\n", bleMode);
    return;
  }

  // ------------------------------------------------------------------
  // CAPACITIVE TOUCH BUTTON (HOLD >= 550ms -> WEB PORTAL QR & IP; TAP -> BACK/PLAY)
  // ------------------------------------------------------------------
  if (hwProfile.hasTouchButton) {
    // 1. Long Press Hold Check (>= 550ms): Show Web Portal QR Code & Local IP
    if (dBtnTouch.isPressed && !dBtnTouch.longPressHandled) {
      if ((now - dBtnTouch.pressStartTime) >= 550) {
        dBtnTouch.longPressHandled = true;
        if (oledMode == OLED_MODE_QR_WEB) {
          oledMode = OLED_MODE_MUSIC;
          soundPlayBack();
          triggerOSD("EXIT QR", 800);
        } else {
          oledMode = OLED_MODE_QR_WEB;
          soundPlayModeSwitch();
          triggerRgbFlash(0, 240, 255, 300);
          triggerOSD("WEB PORTAL QR", 1200);
        }
        return;
      }
    }

    // 2. Short Press on Release (only when not handled as long press)
    if (dBtnTouch.justReleased && !dBtnTouch.longPressHandled) {
      if (oledMode == OLED_MODE_QR_WEB || oledMode == OLED_MODE_QR_WIFI) {
        oledMode = OLED_MODE_MUSIC;
        soundPlayBack();
        triggerOSD("EXIT QR", 800);
        return;
      }

      if (osState == OS_STATE_APP) {
        if (carouselIndex == APP_GAMES) {
          handleGameInput(5); // Touch -> back to game menu / carousel
          return;
        }
        if (carouselIndex == APP_SETTINGS && settingsCategory != SET_CAT_MAIN) {
          settingsCategory = SET_CAT_MAIN; // Return to parent categories list
          soundPlayBack();
          return;
        }
        // Exit App back to Carousel
        osState = OS_STATE_CAROUSEL;
        soundPlayBack();
        triggerOSD("HOME CAROUSEL", 800);
        Serial.println("[OS] Touch -> Exit to Carousel");
      } else {
        // In Carousel: Tap to play/pause media quickly
        sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
        mediaPlaying = !mediaPlaying;
        soundPlaySelect();
        triggerOSD(mediaPlaying ? "PLAY ▶" : "PAUSE ⏸", 1000);
        Serial.println("[OS] Touch -> Quick Play/Pause");
      }
      return;
    }
  }

  // ------------------------------------------------------------------
  // 2. OS_STATE_CAROUSEL (Home App Launcher)
  // ------------------------------------------------------------------
  if (osState == OS_STATE_CAROUSEL) {
    if (hwProfile.numNavButtons == 1) {
      // 1-Button Mode: Short tap advances Carousel, Hold (>450ms) enters App
      if ((dBtnSelect.isPressed || dBtnBoot.isPressed) && !dBtnSelect.longPressHandled) {
        unsigned long holdTime = now - (dBtnSelect.isPressed ? dBtnSelect.pressStartTime : dBtnBoot.pressStartTime);
        if (holdTime > 450) {
          dBtnSelect.longPressHandled = true;
          osState = OS_STATE_APP;
          soundPlaySelect();
          Serial.printf("[CAROUSEL] 1-Btn Hold -> Entering App #%d\n", carouselIndex);
          return;
        }
      }
      if ((dBtnSelect.justReleased || dBtnBoot.justReleased) && !dBtnSelect.longPressHandled) {
        carouselIndex = (carouselIndex + 1) % NUM_APPS;
        carouselSlideOffset = 36.0f;
        soundPlayTick();
        Serial.printf("[CAROUSEL] 1-Btn Tap -> Next App #%d\n", carouselIndex);
        return;
      }
    } else {
      // 3-Button Mode: Left/Right scrolls immediately, Select enters immediately
      if (dBtnLeft.justPressed) {
        carouselIndex = (carouselIndex - 1 + NUM_APPS) % NUM_APPS;
        carouselSlideOffset = -36.0f;
        soundPlayTick();
        Serial.printf("[CAROUSEL] Left -> App #%d\n", carouselIndex);
      }
      else if (dBtnRight.justPressed) {
        carouselIndex = (carouselIndex + 1) % NUM_APPS;
        carouselSlideOffset = 36.0f;
        soundPlayTick();
        Serial.printf("[CAROUSEL] Right -> App #%d\n", carouselIndex);
      }
      else if (selectPressed) {
        osState = OS_STATE_APP;
        soundPlaySelect();
        Serial.printf("[CAROUSEL] Select -> Entering App #%d\n", carouselIndex);
      }
    }
    return;
  }

  // ------------------------------------------------------------------
  // 3. OS_STATE_APP (Inside Focused Application)
  // ------------------------------------------------------------------
  if (osState == OS_STATE_APP) {
    // --- SPECIAL APP ROUTING: RETRO ARCADE MINI GAMES ---
    if (carouselIndex == APP_GAMES) {
      if (dBtnLeft.justPressed) handleGameInput(1);
      else if (dBtnRight.justPressed) handleGameInput(2);
      else if (dBtnSelect.justPressed || dBtnBoot.justPressed) handleGameInput(3);
      else if (dBtnBle.justPressed) handleGameInput(4);
      else if (hwProfile.hasTouchButton && dBtnTouch.justPressed) handleGameInput(5);
      return;
    }

    bool isOneBtn = (hwProfile.numNavButtons == 1);
    static bool oneBtnActionFired = false;
    bool oneBtnAction = false;

    // Reset hold action flag on release
    if (!dBtnSelect.isPressed && !dBtnBoot.isPressed) {
      oneBtnActionFired = false;
    }

    // Long Press Select Handling
    if ((dBtnSelect.isPressed || dBtnBoot.isPressed) && !dBtnSelect.longPressHandled) {
      unsigned long holdTime = now - (dBtnSelect.isPressed ? dBtnSelect.pressStartTime : dBtnBoot.pressStartTime);

      if (isOneBtn) {
        // 1-Button Mode: Hold > 450ms triggers primary Action / Enter / Toggle
        if (holdTime > 450 && !oneBtnActionFired) {
          oneBtnAction = true;
          oneBtnActionFired = true;
        }
        // Hold > 1100ms triggers Emergency Exit back to Parent / Carousel
        if (holdTime > 1100) {
          dBtnSelect.longPressHandled = true;
          if (carouselIndex == APP_SETTINGS && settingsCategory != SET_CAT_MAIN) {
            settingsCategory = SET_CAT_MAIN;
            soundPlayBack();
            return;
          }
          osState = OS_STATE_CAROUSEL;
          soundPlayBack();
          triggerOSD("HOME CAROUSEL", 800);
          Serial.println("[APP] 1-Btn Long Hold -> Exit to Carousel");
          return;
        }
      } else {
        // 3-Button Mode: Hold > 650ms exits to Carousel ONLY if no touch button is attached
        if (!hwProfile.hasTouchButton && holdTime > 650) {
          dBtnSelect.longPressHandled = true;
          if (carouselIndex == APP_SETTINGS && settingsCategory != SET_CAT_MAIN) {
            settingsCategory = SET_CAT_MAIN;
            soundPlayBack();
            return;
          }
          osState = OS_STATE_CAROUSEL;
          soundPlayBack();
          triggerOSD("HOME CAROUSEL", 800);
          Serial.println("[APP] Long Press Select -> Exit to Carousel");
          return;
        }
      }
    }

    // Short tap fired on release (only if hold action didn't fire), OR repeat click on hold
    bool selectShortPress = ((dBtnSelect.justReleased || dBtnBoot.justReleased) && !dBtnSelect.longPressHandled && !oneBtnActionFired)
                         || ((dBtnSelect.justPressed || dBtnBoot.justPressed) && (dBtnSelect.repeatCount > 0 || dBtnBoot.repeatCount > 0));

    switch (carouselIndex) {
      // --------------------------------------------------------------
      // APP 0: NOW PLAYING MUSIC
      // --------------------------------------------------------------
      case APP_MUSIC:
        if (isOneBtn) {
          if (selectShortPress) {
            sendBleMediaKey(KEY_MEDIA_NEXT_TRACK);
            soundPlayTick();
            triggerOSD("NEXT TRACK ►►", 800);
          } else if (oneBtnAction) {
            sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
            mediaPlaying = !mediaPlaying;
            soundPlaySelect();
            triggerOSD(mediaPlaying ? "PLAY ▶" : "PAUSE ⏸", 1000);
          }
        } else {
          if (dBtnLeft.justPressed) {
            sendBleMediaKey(KEY_MEDIA_PREVIOUS_TRACK);
            soundPlayTick();
            triggerOSD("PREV TRACK ◄◄", 800);
          }
          else if (dBtnRight.justPressed) {
            sendBleMediaKey(KEY_MEDIA_NEXT_TRACK);
            soundPlayTick();
            triggerOSD("NEXT TRACK ►►", 800);
          }
          else if (selectShortPress) {
            sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
            mediaPlaying = !mediaPlaying;
            soundPlaySelect();
            triggerOSD(mediaPlaying ? "PLAY ▶" : "PAUSE ⏸", 1000);
          }
        }
        break;

      // --------------------------------------------------------------
      // APP 1: DESK AMBIENT LIGHTS
      // --------------------------------------------------------------
      case APP_LIGHTS:
        if (isOneBtn) {
          if (selectShortPress) {
            currentEffect = (currentEffect + 1) % NUM_EFFECTS;
            powerOn = true;
            applyCurrentLighting(true);
            markSettingsDirty();
            soundPlayTick();
            triggerOSD("FX: " + String(effectNames[currentEffect]), 1200);
          } else if (oneBtnAction) {
            powerOn = !powerOn;
            applyCurrentLighting(true);
            markSettingsDirty();
            soundPlaySelect();
            triggerOSD(powerOn ? "LIGHT: ON" : "LIGHT: OFF", 1200);
          }
        } else {
          if (dBtnLeft.justPressed) {
            currentEffect = (currentEffect - 1 + NUM_EFFECTS) % NUM_EFFECTS;
            powerOn = true;
            applyCurrentLighting(true);
            markSettingsDirty();
            soundPlayTick();
            triggerOSD("FX: " + String(effectNames[currentEffect]), 1200);
          }
          else if (dBtnRight.justPressed) {
            currentEffect = (currentEffect + 1) % NUM_EFFECTS;
            powerOn = true;
            applyCurrentLighting(true);
            markSettingsDirty();
            soundPlayTick();
            triggerOSD("FX: " + String(effectNames[currentEffect]), 1200);
          }
          else if (selectShortPress) {
            powerOn = !powerOn;
            applyCurrentLighting(true);
            markSettingsDirty();
            soundPlaySelect();
            triggerOSD(powerOn ? "LIGHT: ON" : "LIGHT: OFF", 1200);
          }
        }
        break;

      // --------------------------------------------------------------
      // APP 2: BLUETOOTH HID DIAL / MOUSE / KEYBOARD
      // --------------------------------------------------------------
      case APP_BLUETOOTH:
        if (isOneBtn) {
          if (selectShortPress) {
            if (bleMode == BLE_MODE_MEDIA) {
              sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
              soundPlaySelect();
              triggerOSD("PLAY/PAUSE", 800);
            } else if (bleMode == BLE_MODE_MOUSE) {
              sendBleKeyboardKey(KEY_RETURN);
              soundPlaySelect();
              triggerOSD("CLICK: ACTION", 800);
            } else {
              sendBleKeyboardKey('c', 1);
              soundPlayTick();
              triggerOSD("HOTKEY: COPY", 800);
            }
          } else if (oneBtnAction) {
            bleMode = (bleMode + 1) % NUM_BLE_MODES;
            markSettingsDirty();
            soundPlayModeSwitch();
            if (bleMode == BLE_MODE_MEDIA) triggerOSD("BLE: MEDIA DIAL", 1200);
            else if (bleMode == BLE_MODE_MOUSE) triggerOSD("BLE: MOUSE MODE", 1200);
            else triggerOSD("BLE: KEYBOARD", 1200);
          }
        } else {
          if (bleMode == BLE_MODE_MEDIA) {
            if (dBtnLeft.justPressed) {
              sendBleMediaKey(KEY_MEDIA_VOLUME_DOWN);
              soundPlayTick();
              triggerOSD("VOL ▼", 600);
            } else if (dBtnRight.justPressed) {
              sendBleMediaKey(KEY_MEDIA_VOLUME_UP);
              soundPlayTick();
              triggerOSD("VOL ▲", 600);
            } else if (selectShortPress) {
              sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
              soundPlaySelect();
              triggerOSD("PLAY/PAUSE", 800);
            }
          } else if (bleMode == BLE_MODE_MOUSE) {
            if (dBtnLeft.justPressed) {
              sendBleKeyboardKey(KEY_RETURN);
              soundPlayTick();
              triggerOSD("CLICK: PRIMARY", 600);
            } else if (dBtnRight.justPressed) {
              sendBleKeyboardKey(KEY_BACKSPACE);
              soundPlayTick();
              triggerOSD("CLICK: BACK", 600);
            } else if (selectShortPress) {
              sendBleKeyboardKey(KEY_RETURN);
              soundPlaySelect();
              triggerOSD("CLICK: ACTION", 800);
            }
          } else {
            if (dBtnLeft.justPressed) {
              sendBleKeyboardKey('c', 1);
              soundPlayTick();
              triggerOSD("HOTKEY: COPY", 800);
            } else if (dBtnRight.justPressed) {
              sendBleKeyboardKey('v', 1);
              soundPlayTick();
              triggerOSD("HOTKEY: PASTE", 800);
            } else if (selectShortPress) {
              sendBleKeyboardKey('m', 1 | 2);
              soundPlaySelect();
              triggerOSD("HOTKEY: MIC MUTE", 800);
            }
          }
        }
        break;

      // --------------------------------------------------------------
      // APP 3: RETRO CLOCK
      // --------------------------------------------------------------
      case APP_CLOCK:
        if (isOneBtn) {
          if (selectShortPress) {
            clockFace = (clockFace + 1) % 8;
            prefs.putUChar("face", clockFace);
            soundPlayTick();
          } else if (oneBtnAction) {
            soundPlaySelect();
            triggerOSD("FACE SAVED", 800);
          }
        } else {
          if (dBtnLeft.justPressed) {
            clockFace = (clockFace - 1 + 8) % 8;
            prefs.putUChar("face", clockFace);
            soundPlayTick();
          } else if (dBtnRight.justPressed) {
            clockFace = (clockFace + 1) % 8;
            prefs.putUChar("face", clockFace);
            soundPlayTick();
          } else if (selectShortPress) {
            soundPlaySelect();
            triggerOSD("FACE SAVED", 800);
          }
        }
        break;

      // --------------------------------------------------------------
      // APP 4: SENSORS DASHBOARD & ACTUATORS
      // --------------------------------------------------------------
      case APP_SENSORS:
        if (isOneBtn) {
          if (selectShortPress) {
            servoMode = (servoMode + 1) % NUM_SERVO_MODES;
            soundPlaySelect();
            const char* sModes[4] = { "SERVO: VOLUME GAUGE", "SERVO: PLANT GAUGE", "SERVO: PROXIMITY", "SERVO: MANUAL ANGLE" };
            triggerOSD(sModes[servoMode], 1200);
          } else if (oneBtnAction) {
            if (servoMode == SERVO_MODE_MANUAL) {
              servoAngle = (servoAngle >= 180) ? 0 : servoAngle + 30;
              setServoAngle(servoAngle);
              soundPlayTick();
              triggerOSD("ANGLE: " + String(servoAngle) + "°", 600);
            } else {
              gestureControlEnabled = !gestureControlEnabled;
              soundPlayTick();
              triggerOSD(gestureControlEnabled ? "GESTURES: ON" : "GESTURES: OFF", 800);
            }
          }
        } else {
          if (selectShortPress) {
            gestureControlEnabled = !gestureControlEnabled;
            soundPlaySelect();
            triggerOSD(gestureControlEnabled ? "GESTURES: ON" : "GESTURES: OFF", 800);
          } else if (dBtnLeft.justPressed) {
            airFaderMode = (airFaderMode + 1) % 3;
            soundPlayTick();
            const char* afNames[3] = { "AIR-FADER: OFF", "AIR-FADER: BRIGHTNESS", "AIR-FADER: VOLUME" };
            triggerOSD(afNames[airFaderMode], 1000);
          } else if (dBtnRight.justPressed) {
            servoMode = (servoMode + 1) % NUM_SERVO_MODES;
            soundPlayTick();
            const char* sModes[4] = { "SERVO: VOLUME GAUGE", "SERVO: RADAR SWEEP", "SERVO: TARGET FOLLOW", "SERVO: MANUAL ANGLE" };
            triggerOSD(sModes[servoMode], 1000);
          }
        }
        break;

      // --------------------------------------------------------------
      // APP 5: SETTINGS & HIERARCHICAL OS CONFIG
      // --------------------------------------------------------------
      case APP_SETTINGS:
        if (settingsCategory == SET_CAT_MAIN) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSelectIdx = (settingsSelectIdx + 1) % NUM_SET_CATEGORIES;
              soundPlayTick();
            } else if (oneBtnAction) {
              settingsCategory = settingsSelectIdx + 1; // Enter category folder
              settingsSubIdx = 0;
              soundPlaySelect();
            }
          } else {
            // Navigating 5 main folders
            if (dBtnLeft.justPressed) {
              settingsSelectIdx = (settingsSelectIdx - 1 + NUM_SET_CATEGORIES) % NUM_SET_CATEGORIES;
              soundPlayTick();
            } else if (dBtnRight.justPressed) {
              settingsSelectIdx = (settingsSelectIdx + 1) % NUM_SET_CATEGORIES;
              soundPlayTick();
            } else if (selectShortPress) {
              settingsCategory = settingsSelectIdx + 1; // Enter category folder
              settingsSubIdx = 0;
              soundPlaySelect();
            }
          }
        } else if (settingsCategory == SET_CAT_HARDWARE) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 6;
              soundPlayTick();
            } else if (oneBtnAction) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0: hwProfile.hasLeds = !hwProfile.hasLeds; break;
                case 1: hwProfile.hasSonar = !hwProfile.hasSonar; break;
                case 2: hwProfile.hasServo = !hwProfile.hasServo; break;
                case 3: hwProfile.hasSpeaker = !hwProfile.hasSpeaker; break;
                case 4: hwProfile.numNavButtons = (hwProfile.numNavButtons == 3 ? 1 : (hwProfile.numNavButtons == 1 ? 0 : 3)); break;
                case 5: hwProfile.hasTouchButton = !hwProfile.hasTouchButton; break;
              }
              applyHardwareOptimization();
            }
          } else {
            // 6 Hardware Module Attach / Detach Toggles
            if (dBtnLeft.justPressed) {
              settingsSubIdx = (settingsSubIdx - 1 + 6) % 6;
              soundPlayTick();
            } else if (dBtnRight.justPressed) {
              settingsSubIdx = (settingsSubIdx + 1) % 6;
              soundPlayTick();
            } else if (selectShortPress) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0: hwProfile.hasLeds = !hwProfile.hasLeds; break;
                case 1: hwProfile.hasSonar = !hwProfile.hasSonar; break;
                case 2: hwProfile.hasServo = !hwProfile.hasServo; break;
                case 3: hwProfile.hasSpeaker = !hwProfile.hasSpeaker; break;
                case 4: hwProfile.numNavButtons = (hwProfile.numNavButtons == 3 ? 1 : (hwProfile.numNavButtons == 1 ? 0 : 3)); break;
                case 5: hwProfile.hasTouchButton = !hwProfile.hasTouchButton; break;
              }
              applyHardwareOptimization();
            }
          }
        } else if (settingsCategory == SET_CAT_SERVICES) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 5;
              soundPlayTick();
            } else if (oneBtnAction) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0: serviceLeds = !serviceLeds; if (!serviceLeds) { strip.clear(); strip.show(); } else { applyCurrentLighting(true); } break;
                case 1: serviceBle = !serviceBle; break;
                case 2: soundFxEnabled = !soundFxEnabled; break;
                case 3: serviceSensors = !serviceSensors; break;
                case 4: serviceServo = !serviceServo; break;
              }
              markSettingsDirty();
            }
          } else {
            // 5 Runtime Subsystem Engines
            if (dBtnLeft.justPressed) {
              settingsSubIdx = (settingsSubIdx - 1 + 5) % 5;
              soundPlayTick();
            } else if (dBtnRight.justPressed) {
              settingsSubIdx = (settingsSubIdx + 1) % 5;
              soundPlayTick();
            } else if (selectShortPress) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0: serviceLeds = !serviceLeds; if (!serviceLeds) { strip.clear(); strip.show(); } else { applyCurrentLighting(true); } break;
                case 1: serviceBle = !serviceBle; break;
                case 2: soundFxEnabled = !soundFxEnabled; break;
                case 3: serviceSensors = !serviceSensors; break;
                case 4: serviceServo = !serviceServo; break;
              }
              markSettingsDirty();
            }
          }
        } else if (settingsCategory == SET_CAT_DISPLAY) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 3;
              soundPlayTick();
            } else if (oneBtnAction) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0:
                  oledContrast = (oledContrast == 255) ? 60 : (oledContrast == 60 ? 150 : 255);
                  u8g2.setContrast(oledContrast);
                  break;
                case 1:
                  oledInverted = !oledInverted;
                  u8g2.sendF("c", oledInverted ? 0xa7 : 0xa6);
                  break;
                case 2:
                  oledFlipped = !oledFlipped;
                  u8g2.setDisplayRotation(oledFlipped ? U8G2_R2 : U8G2_R0);
                  break;
              }
              markSettingsDirty();
            }
          } else {
            // 3 Display Parameters
            if (dBtnLeft.justPressed) {
              settingsSubIdx = (settingsSubIdx - 1 + 3) % 3;
              soundPlayTick();
            } else if (dBtnRight.justPressed) {
              settingsSubIdx = (settingsSubIdx + 1) % 3;
              soundPlayTick();
            } else if (selectShortPress) {
              soundPlaySelect();
              switch (settingsSubIdx) {
                case 0:
                  oledContrast = (oledContrast == 255) ? 60 : (oledContrast == 60 ? 150 : 255);
                  u8g2.setContrast(oledContrast);
                  break;
                case 1:
                  oledInverted = !oledInverted;
                  u8g2.sendF("c", oledInverted ? 0xa7 : 0xa6);
                  break;
                case 2:
                  oledFlipped = !oledFlipped;
                  u8g2.setDisplayRotation(oledFlipped ? U8G2_R2 : U8G2_R0);
                  break;
              }
              markSettingsDirty();
            }
          }
        } else if (settingsCategory == SET_CAT_RADAR) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 4;
              soundPlayTick();
            } else if (oneBtnAction) {
              switch (settingsSubIdx) {
                case 0:
                  presenceDistanceCm = (presenceDistanceCm == 40 ? 65 : (presenceDistanceCm == 65 ? 100 : (presenceDistanceCm == 100 ? 150 : 40)));
                  prefs.putUShort("pres_dist", presenceDistanceCm);
                  triggerOSD("RADIUS: " + String(presenceDistanceCm) + "cm", 800);
                  soundPlaySelect();
                  break;
                case 1:
                  airFaderMode = (airFaderMode + 1) % 3;
                  prefs.putUChar("air_fader", airFaderMode);
                  triggerOSD(airFaderMode == 1 ? "AIR: BRI" : (airFaderMode == 2 ? "AIR: VOL" : "AIR: OFF"), 800);
                  soundPlaySelect();
                  break;
                case 2:
                  presenceWakeEnabled = !presenceWakeEnabled;
                  prefs.putBool("pres_wake", presenceWakeEnabled);
                  triggerOSD(presenceWakeEnabled ? "PRES WAKE: ON" : "PRES WAKE: OFF", 800);
                  soundPlaySelect();
                  break;
                case 3:
                  calibG = (calibG == 195) ? 150 : (calibG == 150 ? 255 : 195);
                  applyCurrentLighting(true);
                  triggerOSD("ANTI-GREEN: " + String(map(calibG, 0, 255, 0, 100)) + "%", 800);
                  soundPlaySelect();
                  break;
              }
            }
          } else {
            // 4 Radar & Display items
            if (dBtnLeft.justPressed) {
              settingsSubIdx = (settingsSubIdx - 1 + 4) % 4;
              soundPlayTick();
            } else if (dBtnRight.justPressed) {
              settingsSubIdx = (settingsSubIdx + 1) % 4;
              soundPlayTick();
            } else if (selectShortPress) {
              switch (settingsSubIdx) {
                case 0:
                  presenceDistanceCm = (presenceDistanceCm == 40 ? 65 : (presenceDistanceCm == 65 ? 100 : (presenceDistanceCm == 100 ? 150 : 40)));
                  prefs.putUShort("pres_dist", presenceDistanceCm);
                  triggerOSD("RADIUS: " + String(presenceDistanceCm) + "cm", 800);
                  soundPlaySelect();
                  break;
                case 1:
                  airFaderMode = (airFaderMode + 1) % 3;
                  prefs.putUChar("air_fader", airFaderMode);
                  triggerOSD(airFaderMode == 1 ? "AIR: BRI" : (airFaderMode == 2 ? "AIR: VOL" : "AIR: OFF"), 800);
                  soundPlaySelect();
                  break;
                case 2:
                  presenceWakeEnabled = !presenceWakeEnabled;
                  prefs.putBool("pres_wake", presenceWakeEnabled);
                  triggerOSD(presenceWakeEnabled ? "PRES WAKE: ON" : "PRES WAKE: OFF", 800);
                  soundPlaySelect();
                  break;
                case 3:
                  calibG = (calibG == 195) ? 150 : (calibG == 150 ? 255 : 195);
                  applyCurrentLighting(true);
                  triggerOSD("ANTI-GREEN: " + String(map(calibG, 0, 255, 0, 100)) + "%", 800);
                  soundPlaySelect();
                  break;
              }
            }
          }
        } else if (settingsCategory == SET_CAT_RGB) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 4;
              soundPlayTick();
            } else if (oneBtnAction) {
              switch (settingsSubIdx) {
                case 0:
                  rgbInternalMode = (rgbInternalMode + 1) % 8;
                  triggerOSD(rgbModeNames[rgbInternalMode], 800);
                  soundPlaySelect();
                  break;
                case 1:
                  rgbInternalBrightness = (rgbInternalBrightness >= 230) ? 25 : rgbInternalBrightness + 35;
                  triggerOSD("RGB BRI: " + String(map(rgbInternalBrightness, 0, 255, 0, 100)) + "%", 800);
                  soundPlaySelect();
                  break;
                case 2:
                  rgbCustomColorIdx = (rgbCustomColorIdx + 1) % 8;
                  rgbCustomR = rgbColorPresets[rgbCustomColorIdx][0];
                  rgbCustomG = rgbColorPresets[rgbCustomColorIdx][1];
                  rgbCustomB = rgbColorPresets[rgbCustomColorIdx][2];
                  triggerOSD("RGB: " + String(rgbColorNames[rgbCustomColorIdx]), 800);
                  soundPlaySelect();
                  break;
                case 3:
                  serviceRgbInternal = !serviceRgbInternal;
                  triggerOSD(serviceRgbInternal ? "RGB: ONLINE" : "RGB: MUTED", 800);
                  soundPlaySelect();
                  break;
              }
              markSettingsDirty();
            }
          } else {
            // 4 Items: 0: Mode, 1: Brightness, 2: Color, 3: Power
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 4;
              soundPlayTick();
            } else if (dBtnLeft.justPressed) {
              switch (settingsSubIdx) {
                case 0:
                  rgbInternalMode = (rgbInternalMode - 1 + 8) % 8;
                  triggerOSD(rgbModeNames[rgbInternalMode], 800);
                  break;
                case 1:
                  rgbInternalBrightness = (rgbInternalBrightness <= 25) ? 255 : rgbInternalBrightness - 25;
                  triggerOSD("RGB BRI: " + String(map(rgbInternalBrightness, 0, 255, 0, 100)) + "%", 800);
                  break;
                case 2:
                  rgbCustomColorIdx = (rgbCustomColorIdx - 1 + 8) % 8;
                  rgbCustomR = rgbColorPresets[rgbCustomColorIdx][0];
                  rgbCustomG = rgbColorPresets[rgbCustomColorIdx][1];
                  rgbCustomB = rgbColorPresets[rgbCustomColorIdx][2];
                  triggerOSD("RGB: " + String(rgbColorNames[rgbCustomColorIdx]), 800);
                  break;
                case 3:
                  serviceRgbInternal = !serviceRgbInternal;
                  triggerOSD(serviceRgbInternal ? "RGB: ONLINE" : "RGB: MUTED", 800);
                  break;
              }
              soundPlayTick();
              markSettingsDirty();
            } else if (dBtnRight.justPressed) {
              switch (settingsSubIdx) {
                case 0:
                  rgbInternalMode = (rgbInternalMode + 1) % 8;
                  triggerOSD(rgbModeNames[rgbInternalMode], 800);
                  break;
                case 1:
                  rgbInternalBrightness = (rgbInternalBrightness >= 235) ? 25 : rgbInternalBrightness + 25;
                  triggerOSD("RGB BRI: " + String(map(rgbInternalBrightness, 0, 255, 0, 100)) + "%", 800);
                  break;
                case 2:
                  rgbCustomColorIdx = (rgbCustomColorIdx + 1) % 8;
                  rgbCustomR = rgbColorPresets[rgbCustomColorIdx][0];
                  rgbCustomG = rgbColorPresets[rgbCustomColorIdx][1];
                  rgbCustomB = rgbColorPresets[rgbCustomColorIdx][2];
                  triggerOSD("RGB: " + String(rgbColorNames[rgbCustomColorIdx]), 800);
                  break;
                case 3:
                  serviceRgbInternal = !serviceRgbInternal;
                  triggerOSD(serviceRgbInternal ? "RGB: ONLINE" : "RGB: MUTED", 800);
                  break;
              }
              soundPlayTick();
              markSettingsDirty();
            }
          }
        } else if (settingsCategory == SET_CAT_SYSTEM) {
          if (isOneBtn) {
            if (selectShortPress) {
              settingsSubIdx = (settingsSubIdx + 1) % 2;
              soundPlayTick();
            } else if (oneBtnAction) {
              if (settingsSubIdx == 0) {
                oledMode = OLED_MODE_QR_WEB;
                soundPlaySelect();
              } else {
                soundPlaySelect();
                triggerOSD("RESTARTING...", 1000);
                delay(300);
                ESP.restart();
              }
            }
          } else {
            if (dBtnLeft.justPressed || dBtnRight.justPressed) {
              settingsSubIdx = (settingsSubIdx + 1) % 2;
              soundPlayTick();
            } else if (selectShortPress) {
              if (settingsSubIdx == 0) {
                oledMode = OLED_MODE_QR_WEB;
                soundPlaySelect();
              } else {
                soundPlaySelect();
                triggerOSD("RESTARTING...", 1000);
                delay(300);
                ESP.restart();
              }
            }
          }
        }
        break;
    }
  }
}

// ====================================================================
// SERIAL MEDIA BRIDGE (For PC / Laptop Companion Daemon)
// ====================================================================
inline void parseMediaString(String data) {
  int idx1 = data.indexOf('|');
  int idx2 = data.indexOf('|', idx1 + 1);
  int idx3 = data.indexOf('|', idx2 + 1);
  int idx4 = data.indexOf('|', idx3 + 1);
  int idx5 = data.indexOf('|', idx4 + 1);

  if (idx1 > 0 && idx2 > 0) {
    mediaApp = data.substring(0, idx1);
    mediaApp.toLowerCase();
    mediaTitle = data.substring(idx1 + 1, idx2);
    mediaArtist = data.substring(idx2 + 1, idx3 > 0 ? idx3 : data.length());
    if (idx3 > 0 && idx4 > 0) {
      mediaPos = data.substring(idx3 + 1, idx4).toInt();
      mediaDur = data.substring(idx4 + 1, idx5 > 0 ? idx5 : data.length()).toInt();
    }
    if (idx5 > 0) {
      String st = data.substring(idx5 + 1);
      st.toLowerCase();
      mediaPlaying = (st.indexOf("play") >= 0);
    }
    lastMediaUpdate = millis();
    scrollOffset = 0;
  }
}

inline void handleSerialMedia() {
  static String serialBuffer = "";
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      serialBuffer.trim();
      if (serialBuffer.length() > 0) {
        if (serialBuffer.startsWith("MEDIA:")) {
          parseMediaString(serialBuffer.substring(6));
        } else if (serialBuffer.equalsIgnoreCase("STATUS")) {
          Serial.printf("{\"dist_cm\":%.1f,\"air_fader\":%d,\"pres_dist\":%d,\"servo_deg\":%d,\"temp\":%.1f,\"ble_mode\":%d,\"power\":%s,\"heap\":%u}\n",
                        sonarDistanceCm, airFaderMode, presenceDistanceCm, servoAngle, temperatureRead(), bleMode, powerOn ? "true" : "false", ESP.getFreeHeap());
        } else if (serialBuffer.equalsIgnoreCase("HELP")) {
          Serial.println("LumiOS CLI: STATUS, SERVO:<deg>, LED:<1/0>, MODE:<0..2>, AIR:<0..2>, REBOOT");
        } else if (serialBuffer.startsWith("AIR:")) {
          airFaderMode = (uint8_t)constrain(serialBuffer.substring(4).toInt(), 0, 2);
          Serial.printf("[CLI] Air-Fader set to mode %d\n", airFaderMode);
        } else if (serialBuffer.startsWith("SERVO:")) {
          int ang = serialBuffer.substring(6).toInt();
          setServoAngle(ang);
          Serial.printf("[CLI] Servo set to %d deg\n", servoAngle);
        } else if (serialBuffer.startsWith("LED:")) {
          powerOn = (serialBuffer.substring(4).toInt() == 1);
          applyCurrentLighting(true);
          Serial.printf("[CLI] LED power: %s\n", powerOn ? "ON" : "OFF");
        } else if (serialBuffer.startsWith("MODE:")) {
          bleMode = constrain(serialBuffer.substring(5).toInt(), 0, NUM_BLE_MODES - 1);
          Serial.printf("[CLI] BLE Mode: %d\n", bleMode);
        } else if (serialBuffer.equalsIgnoreCase("REBOOT")) {
          Serial.println("[CLI] Rebooting...");
          delay(100);
          ESP.restart();
        }
        Serial.flush();
      }
      serialBuffer = "";
    } else if (c != '\r') {
      if (serialBuffer.length() < 250) serialBuffer += c;
    }
  }
}
