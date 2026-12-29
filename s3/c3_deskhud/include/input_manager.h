#pragma once
#include <Arduino.h>
#include "state.h"
#include "storage_cfg.h"

// Forward declaration to send commands back to PC daemon
void sendPcAction(const char* cmd, const char* arg1 = nullptr, const char* arg2 = nullptr);
void triggerOsd(const String& msg, unsigned long durationMs = OSD_DURATION_MS);

namespace InputMgr {

struct DebouncedPin {
  int8_t pin = -1;
  bool activeHigh = false;
  bool stableState = false;
  bool lastRaw = false;
  unsigned long lastChangeMs = 0;
  unsigned long pressStartMs = 0;
  bool holdFired = false;
  uint8_t tapCount = 0;
  unsigned long lastReleaseMs = 0;
};

static DebouncedPin touchDev;
static DebouncedPin btnDev;
static DebouncedPin bootBtnDev; // Optional onboard GPIO9 fallback if not used by I2C

inline void setup() {
  touchDev.pin = hwCfg.touchPin;
  touchDev.activeHigh = hwCfg.touchActiveHigh;
  if (touchDev.pin >= 0 && touchDev.pin != hwCfg.sdaPin && touchDev.pin != hwCfg.sclPin) {
    pinMode(touchDev.pin, hwCfg.touchActiveHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
  } else {
    touchDev.pin = -1;
  }

  btnDev.pin = hwCfg.btnPin;
  btnDev.activeHigh = false;
  if (btnDev.pin >= 0 && btnDev.pin != hwCfg.sdaPin && btnDev.pin != hwCfg.sclPin) {
    pinMode(btnDev.pin, INPUT_PULLUP);
  } else {
    btnDev.pin = -1;
  }

  // Enable onboard BOOT (GPIO9) as an extra/fallback button only if it's not already assigned
  if (FALLBACK_BOOT_BTN_PIN != hwCfg.sdaPin &&
      FALLBACK_BOOT_BTN_PIN != hwCfg.sclPin &&
      FALLBACK_BOOT_BTN_PIN != hwCfg.touchPin &&
      FALLBACK_BOOT_BTN_PIN != hwCfg.btnPin) {
    bootBtnDev.pin = FALLBACK_BOOT_BTN_PIN;
    bootBtnDev.activeHigh = false;
    pinMode(bootBtnDev.pin, INPUT_PULLUP);
  } else {
    bootBtnDev.pin = -1;
  }
}

enum class InputEvent : uint8_t {
  NONE = 0,
  SINGLE,
  DOUBLE,
  HOLD
};

inline InputEvent pollDevice(DebouncedPin& d, unsigned long debounceMs, unsigned long doubleMs, unsigned long holdMs) {
  if (d.pin < 0) return InputEvent::NONE;
  unsigned long now = millis();
  bool raw = (digitalRead(d.pin) == HIGH);
  if (!d.activeHigh) raw = !raw;

  if (raw != d.lastRaw) {
    d.lastRaw = raw;
    d.lastChangeMs = now;
  }

  if ((now - d.lastChangeMs) >= debounceMs && raw != d.stableState) {
    d.stableState = raw;
    if (d.stableState) {
      d.pressStartMs = now;
      d.holdFired = false;
    } else {
      if (!d.holdFired) {
        d.tapCount++;
        d.lastReleaseMs = now;
        if (d.tapCount >= 2) {
          d.tapCount = 0;
          return InputEvent::DOUBLE;
        }
      }
    }
  }

  if (d.stableState && !d.holdFired && (now - d.pressStartMs) >= holdMs) {
    d.holdFired = true;
    d.tapCount = 0;
    return InputEvent::HOLD;
  }

  if (d.tapCount == 1 && !d.stableState && (now - d.lastReleaseMs) >= doubleMs) {
    d.tapCount = 0;
    return InputEvent::SINGLE;
  }

  return InputEvent::NONE;
}

inline void switchPage(HudPage next, int8_t dir = 1) {
  if (next == hudState.currentPage) return;
  hudState.prevPage = hudState.currentPage;
  hudState.currentPage = next;
  hudState.transitionDir = dir;
  hudState.transitionStartMs = millis();
  StorageCfg::saveUiPrefs();
}

inline void handleTouchEvent(InputEvent ev) {
  if (ev == InputEvent::NONE) return;
  hudState.lastInputMs = millis();

  // Dismiss toast immediately on touch
  if (hudState.toastActive) {
    hudState.toastActive = false;
  }

  if (ev == InputEvent::DOUBLE) {
    hudState.inJumpDock = false;
    hudState.inScreensaver = !hudState.inScreensaver;
    triggerOsd(hudState.inScreensaver ? "SCREENSAVER" : "HUD ACTIVE", 900);
    return;
  }

  if (ev == InputEvent::HOLD) {
    if (hudState.inScreensaver && hudState.saverMode == SAVER_CYBER_CAT) {
      hudState.lastPetMs = millis();
      hudState.petHappy = true;
      triggerOsd("<3 PURR <3", 900);
      return;
    }
    hudState.inScreensaver = false;
    hudState.inJumpDock = !hudState.inJumpDock;
    hudState.dockCursor = (uint8_t)hudState.currentPage;
    return;
  }

  // Single Touch Tap
  if (hudState.inScreensaver) {
    // In interactive Life/Boids or CyberCat, single tap interacts; otherwise wakes HUD!
    if (hudState.saverMode == SAVER_CYBER_CAT || hudState.saverMode == SAVER_LIFE_BOIDS) {
      hudState.lastPetMs = millis();
      hudState.petHappy = true;
    } else {
      hudState.inScreensaver = false;
    }
    return;
  }

  if (hudState.inJumpDock) {
    hudState.dockCursor = (hudState.dockCursor + 1) % PAGE_COUNT;
    return;
  }

  // Inside Notification Center or Action Launcher, Touch Tap scrolls items;
  // Wait—keep navigation predictable: Touch Tap ALWAYS cycles pages unless in Dock,
  // OR inside Actions/Notifs? Let's make Touch Tap cycle pages globally,
  // and wait: if Touch cycles pages, how do we scroll items on Actions/Notifs?
  // Smart solution: On Notifs/Actions, Button Single-Click executes/dismisses,
  // or Touch cycles pages and Button Double-Click scrolls? No! Even better:
  // On PAGE_ACTIONS and PAGE_NOTIFS, Touch Tap cycles items until the end (or Button Double-Click cycles items, OR Touch Tap cycles pages and Button Click cycles actions!).
  // Let's keep Touch = Navigate/Scroll crystal clear:
  // - Touch Tap: cycles pages; on PAGE_ACTIONS or PAGE_NOTIFS (when >1 item),
  //   let's use Button Double-Click to cycle items, OR Touch Tap cycles pages & long-hold opens Jump Dock!
  //   Actually, cycling items with Touch Tap on PAGE_ACTIONS / PAGE_NOTIFS traps the user if they don't know how to exit.
  //   Instead: Touch Tap ALWAYS goes to Next Page (zero confusion!), and on PAGE_ACTIONS / PAGE_NOTIFS,
  //   Button Click activates/dismisses, Button Double-Click advances to next action/notification!
  HudPage next = (HudPage)((hudState.currentPage + 1) % PAGE_COUNT);
  switchPage(next, +1);
}

inline void executeQuickAction(uint8_t idx) {
  switch (idx) {
    case ACT_MIC_MUTE:
      sendPcAction("mic_mute");
      triggerOsd(mediaState.micMuted ? "MIC ON" : "MIC MUTED");
      break;
    case ACT_AUDIO_SWITCH:
      sendPcAction("audio_switch");
      triggerOsd("AUDIO OUT ->");
      break;
    case ACT_PLAY_PAUSE:
      sendPcAction("media", "toggle");
      triggerOsd("PLAY / PAUSE");
      break;
    case ACT_LOCK_PC:
      sendPcAction("action", "lock");
      triggerOsd("LOCKING PC");
      break;
    case ACT_SCREENSHOT:
      sendPcAction("action", "screenshot");
      triggerOsd("SCREENSHOT!");
      break;
    case ACT_CUSTOM_CMD:
      sendPcAction("action", "custom");
      triggerOsd("CUSTOM CMD");
      break;
  }
}

inline void handleButtonEvent(InputEvent ev) {
  if (ev == InputEvent::NONE) return;
  hudState.lastInputMs = millis();

  // Global Long Press: Instant Mic Mute toggle from anywhere!
  if (ev == InputEvent::HOLD) {
    sendPcAction("mic_mute");
    mediaState.micMuted = !mediaState.micMuted;
    triggerOsd(mediaState.micMuted ? "MIC MUTED!" : "MIC LIVE!");
    return;
  }

  // If toast is showing, Button Single Click dismisses toast
  if (hudState.toastActive && ev == InputEvent::SINGLE) {
    hudState.toastActive = false;
    return;
  }

  // Jump Dock open: Button Single selects page
  if (hudState.inJumpDock) {
    if (ev == InputEvent::SINGLE) {
      hudState.inJumpDock = false;
      switchPage((HudPage)hudState.dockCursor, +1);
    } else if (ev == InputEvent::DOUBLE) {
      hudState.inJumpDock = false;
    }
    return;
  }

  // In Screensaver: Button Single cycles between the 6 screensaver modes; Double exits
  if (hudState.inScreensaver) {
    if (ev == InputEvent::SINGLE) {
      hudState.saverMode = (SaverMode)((hudState.saverMode + 1) % SAVER_COUNT);
      StorageCfg::saveUiPrefs();
      const char* names[SAVER_COUNT] = {
        "CYBER CAT", "3D POLY", "SYNTHWAVE", "LIFE BOIDS", "MORPH CLK", "MATRIX"
      };
      triggerOsd(names[hudState.saverMode], 1000);
    } else if (ev == InputEvent::DOUBLE) {
      hudState.inScreensaver = false;
    }
    return;
  }

  // Context-aware Button actions per page
  switch (hudState.currentPage) {
    case PAGE_MEDIA:
      if (ev == InputEvent::SINGLE) {
        sendPcAction("media", "toggle");
        triggerOsd(mediaState.status == 1 ? "PAUSE ||" : "PLAY >");
      } else if (ev == InputEvent::DOUBLE) {
        sendPcAction("media", "next");
        triggerOsd("NEXT >>");
      }
      break;

    case PAGE_VITALS:
      if (ev == InputEvent::SINGLE || ev == InputEvent::DOUBLE) {
        hudState.vitalsDeepView = !hudState.vitalsDeepView;
        triggerOsd(hudState.vitalsDeepView ? "TOP PROCS" : "OVERVIEW", 800);
      }
      break;

    case PAGE_NETWORK:
      if (ev == InputEvent::SINGLE) {
        sendPcAction("refresh");
        triggerOsd("PING PC", 700);
      } else if (ev == InputEvent::DOUBLE) {
        hudState.inScreensaver = true;
      }
      break;

    case PAGE_NOTIFS:
      if (ev == InputEvent::SINGLE) {
        // Dismiss current notification
        if (hudState.notifCount > 0) {
          uint8_t idx = hudState.notifCursor % hudState.notifCount;
          for (uint8_t i = idx; i + 1 < hudState.notifCount; i++) {
            hudState.notifs[i] = hudState.notifs[i + 1];
          }
          hudState.notifCount--;
          if (hudState.notifCursor >= hudState.notifCount && hudState.notifCount > 0) {
            hudState.notifCursor = hudState.notifCount - 1;
          }
          hudState.unreadCount = 0;
          for (uint8_t i = 0; i < hudState.notifCount; i++) {
            if (hudState.notifs[i].unread) hudState.unreadCount++;
          }
          triggerOsd("DISMISSED", 700);
        }
      } else if (ev == InputEvent::DOUBLE) {
        if (hudState.notifCount > 0) {
          hudState.notifCursor = (hudState.notifCursor + 1) % hudState.notifCount;
          hudState.notifs[hudState.notifCursor].unread = false;
          hudState.unreadCount = 0;
          for (uint8_t i = 0; i < hudState.notifCount; i++) {
            if (hudState.notifs[i].unread) hudState.unreadCount++;
          }
        }
      }
      break;

    case PAGE_POMODORO:
      if (ev == InputEvent::SINGLE) {
        pomoState.running = !pomoState.running;
        pomoState.lastTickMs = millis();
        triggerOsd(pomoState.running ? "FOCUS START" : "PAUSED", 900);
      } else if (ev == InputEvent::DOUBLE) {
        pomoState.running = false;
        pomoState.isBreak = !pomoState.isBreak;
        pomoState.remainSec = (pomoState.isBreak ? pomoState.breakMin : pomoState.workMin) * 60;
        triggerOsd(pomoState.isBreak ? "BREAK MODE" : "WORK RESET", 900);
      }
      break;

    case PAGE_ACTIONS:
      if (ev == InputEvent::SINGLE) {
        executeQuickAction(hudState.actionCursor);
      } else if (ev == InputEvent::DOUBLE) {
        hudState.actionCursor = (hudState.actionCursor + 1) % ACT_COUNT;
      }
      break;

    case PAGE_CLOCK:
      if (ev == InputEvent::SINGLE) {
        hudState.inScreensaver = true;
      } else if (ev == InputEvent::DOUBLE) {
        sendPcAction("media", "toggle");
        triggerOsd("PLAY / PAUSE", 800);
      }
      break;

    default:
      break;
  }
}

inline void loop() {
  InputEvent tEv = pollDevice(touchDev, TOUCH_DEBOUNCE_MS, TOUCH_DOUBLE_TAP_MS, TOUCH_HOLD_MS);
  if (tEv != InputEvent::NONE) handleTouchEvent(tEv);

  InputEvent bEv = pollDevice(btnDev, BTN_DEBOUNCE_MS, BTN_DOUBLE_CLICK_MS, BTN_LONG_PRESS_MS);
  if (bEv != InputEvent::NONE) handleButtonEvent(bEv);

  InputEvent fbEv = pollDevice(bootBtnDev, BTN_DEBOUNCE_MS, BTN_DOUBLE_CLICK_MS, BTN_LONG_PRESS_MS);
  if (fbEv != InputEvent::NONE) handleButtonEvent(fbEv);
}

} // namespace InputMgr
