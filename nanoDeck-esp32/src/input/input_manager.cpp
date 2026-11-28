#include "input_manager.h"
#include <Arduino.h>

namespace InputManager {

struct BtnState {
    uint8_t  pin;
    bool     lastRawState   = false;
    bool     debouncedState = false;
    uint32_t lastChangeTime = 0;

    bool     isPressed      = false;
    uint32_t pressedAt      = 0;
    bool     shortFired     = false;
    bool     longFired      = false;
    bool     absorbed       = false;

    BtnState(uint8_t p) : pin(p) {}
};

static BtnState sL(PIN_SW_LEFT);
static BtnState sR(PIN_SW_RIGHT);

static inline bool readRaw(uint8_t pin) {
    return digitalRead(pin) == LOW;
}

static inline void emit(ButtonEvent::Type t) {
    ButtonEvent ev{ t };
    if (g_btnQueue) {
        xQueueSend(g_btnQueue, &ev, 0);
    }
}

static void updateBtn(BtnState& s, bool isRight, uint32_t now) {
    bool raw = readRaw(s.pin);
    if (raw != s.lastRawState) {
        s.lastChangeTime = now;
        s.lastRawState   = raw;
    }

    if ((now - s.lastChangeTime) >= (uint32_t)DEBOUNCE_MS) {
        if (s.debouncedState != raw) {
            s.debouncedState = raw;

            if (s.debouncedState) {
                // Button fell into pressed state (LOW)
                s.isPressed  = true;
                s.pressedAt  = now;
                s.shortFired = false;
                s.longFired  = false;
                s.absorbed   = false;
            } else {
                // Button rose to released state (HIGH)
                if (s.isPressed) {
                    s.isPressed = false;
                    if (!s.absorbed) {
                        if (isRight) {
                            if (!s.longFired) emit(ButtonEvent::RIGHT_SINGLE);
                        } else {
                            if (!s.shortFired) emit(ButtonEvent::LEFT_SINGLE);
                        }
                    }
                    s.absorbed = false;
                }
            }
        }
    }

    // Active hold checks while debounced pressed
    if (s.isPressed && !s.absorbed) {
        uint32_t held = now - s.pressedAt;
        if (isRight) {
            if (!s.longFired && held >= (uint32_t)LONG_PRESS_MS) {
                s.longFired = true;
                emit(ButtonEvent::RIGHT_LONG);
            }
        } else {
            if (!s.shortFired && held >= (uint32_t)SHORT_HOLD_MS) {
                s.shortFired = true;
                emit(ButtonEvent::LEFT_HOLD);
            }
        }
    }
}

void begin() {
    pinMode(PIN_SW_LEFT,  INPUT_PULLUP);
    pinMode(PIN_SW_RIGHT, INPUT_PULLUP);
}

void update() {
    uint32_t now = millis();

    // Simultaneous BOTH detection
    bool rawL = readRaw(PIN_SW_LEFT);
    bool rawR = readRaw(PIN_SW_RIGHT);

    static uint32_t bothStart = 0;
    static bool     bothFired = false;

    if (rawL && rawR) {
        if (bothStart == 0) bothStart = now;
        if (!bothFired && (now - bothStart >= (uint32_t)BOTH_PRESS_MS)) {
            bothFired   = true;
            sL.absorbed = true;
            sR.absorbed = true;
            emit(ButtonEvent::BOTH);
        }
    } else {
        if (!rawL && !rawR) {
            bothStart = 0;
            bothFired = false;
        }
    }

    updateBtn(sL, false, now);
    updateBtn(sR, true,  now);
}

} // namespace InputManager
