#include "input_manager.h"
#include <Arduino.h>

namespace InputManager {

struct BtnTracker {
    bool     prevRaw    = false;
    bool     pressed    = false;
    bool     shortFired = false;
    bool     longFired  = false;
    bool     absorbed   = false;
    uint32_t pressedAt  = 0;
    uint32_t releasedAt = 0;
};

static BtnTracker sL, sR;

static inline bool readRaw(uint8_t pin) { return digitalRead(pin) == LOW; }

static inline void emit(ButtonEvent::Type t) {
    ButtonEvent ev{ t };
    xQueueSend(g_btnQueue, &ev, 0);
}

static void processBtn(BtnTracker& s, uint8_t pin, bool isRight) {
    uint32_t now = millis();
    bool raw = readRaw(pin);

    bool rose = (!s.prevRaw && raw);
    bool fell = (s.prevRaw  && !raw);
    s.prevRaw = raw;

    // Press with debounce
    if (rose && !s.pressed) {
        if (now - s.releasedAt >= (uint32_t)DEBOUNCE_MS) {
            s.pressed    = true;
            s.pressedAt  = now;
            s.shortFired = false;
            s.longFired  = false;
        }
    }

    // Hold checks while pressed
    if (s.pressed && !s.absorbed) {
        uint32_t held = now - s.pressedAt;

        if (isRight) {
            // Right button: Long hold -> App Drawer
            if (!s.longFired && held >= (uint32_t)LONG_PRESS_MS) {
                s.longFired = true;
                emit(ButtonEvent::RIGHT_LONG);
            }
        } else {
            // Left button: Short hold -> Back / Previous
            if (!s.shortFired && held >= (uint32_t)SHORT_HOLD_MS) {
                s.shortFired = true;
                emit(ButtonEvent::LEFT_HOLD);
            }
        }
    }

    // Release: Instant-trigger single tap if no hold/absorption occurred
    if (fell && s.pressed) {
        s.pressed    = false;
        s.releasedAt = now;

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

void begin() {
    pinMode(PIN_SW_LEFT,  INPUT_PULLUP);
    pinMode(PIN_SW_RIGHT, INPUT_PULLUP);
    uint32_t t = millis() - DEBOUNCE_MS - 1;
    sL.releasedAt = sR.releasedAt = t;
}

void update() {
    uint32_t now = millis();
    bool rawL = readRaw(PIN_SW_LEFT);
    bool rawR = readRaw(PIN_SW_RIGHT);

    static uint32_t bothStart = 0;
    static bool     bothFired = false;

    // Simultaneous BOTH detection
    if (rawL && rawR) {
        if (bothStart == 0) bothStart = now;
        if (!bothFired && (now - bothStart >= (uint32_t)BOTH_PRESS_MS)) {
            bothFired = true;
            emit(ButtonEvent::BOTH);
            sL.absorbed = true;
            sR.absorbed = true;
        }
    } else {
        if (!rawL && !rawR) {
            bothStart = 0;
            bothFired = false;
        }
    }

    processBtn(sL, PIN_SW_LEFT,  false);
    processBtn(sR, PIN_SW_RIGHT, true);
}

} // namespace InputManager
