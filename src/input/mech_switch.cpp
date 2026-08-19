/*
 * MechSwitch — Button gesture state machine (REWRITTEN v1.1)
 *
 * ROOT CAUSE of original bugs:
 *   1. Release detection was inside `if(raw != prevRaw)` block — while a button
 *      is held, raw == prevRaw == true, so the block is never entered and the
 *      release event is NEVER detected. Button appears stuck.
 *   2. bothFired flag blocked processBtn entirely, permanently suppressing
 *      individual button events after any BOTH press.
 *   3. tapCount reset inside long-press handler ran before release could
 *      increment it, leaving stale counts that fired spurious single-taps.
 *
 * FIX: prevRaw is ALWAYS updated unconditionally. Edge detection uses local
 *      `rose`/`fell` flags. BOTH absorption uses per-button `absorbed` flags
 *      cleared on individual release. Long-press flag gates the tap window.
 */
#include "mech_switch.h"
#include <Arduino.h>

namespace MechSwitch {

struct BtnState {
    bool     prevRaw    = false;
    bool     pressed    = false;
    bool     longFired  = false;
    bool     absorbed   = false;   // consumed by BOTH press
    uint32_t pressedAt  = 0;
    uint32_t releasedAt = 0;
    uint8_t  tapCount   = 0;
};

static BtnState sL, sR;

static inline bool rawRead(uint8_t pin) { return digitalRead(pin) == LOW; }
static inline void emit(ButtonEvent::Type t) {
    ButtonEvent ev{ t };
    xQueueSend(g_btnQueue, &ev, 0);
}

static void processBtn(BtnState& s, uint8_t pin, bool isRight) {
    uint32_t now = millis();
    bool raw  = rawRead(pin);

    // Edge detection — prevRaw updated UNCONDITIONALLY (fixes the main bug)
    bool rose = (!s.prevRaw && raw);
    bool fell = (s.prevRaw  && !raw);
    s.prevRaw = raw;

    // Press (with debounce)
    if (rose && !s.pressed) {
        if (now - s.releasedAt >= (uint32_t)DEBOUNCE_MS) {
            s.pressed   = true;
            s.pressedAt = now;
            s.longFired = false;
        }
    }

    // Release
    if (fell && s.pressed) {
        s.pressed    = false;
        s.releasedAt = now;
        if (!s.absorbed && !s.longFired) {
            s.tapCount++;
        }
        s.absorbed = false;   // clear absorption flag on release
    }

    // Long-press (while held)
    if (s.pressed && !s.longFired && !s.absorbed) {
        if (now - s.pressedAt >= (uint32_t)LONG_PRESS_MS) {
            s.longFired = true;
            s.tapCount  = 0;
            if (isRight) emit(ButtonEvent::RIGHT_LONG);
        }
    }

    // Double-tap window: emit once DOUBLE_TAP_MS passes with no new press
    if (!s.pressed && s.tapCount > 0) {
        if (now - s.releasedAt >= (uint32_t)DOUBLE_TAP_MS) {
            if (!isRight) {
                if (s.tapCount == 1) emit(ButtonEvent::LEFT_SINGLE);
                else                 emit(ButtonEvent::LEFT_DOUBLE);
            } else {
                if (s.tapCount == 1 && !s.longFired) emit(ButtonEvent::RIGHT_SINGLE);
            }
            s.tapCount  = 0;
            s.longFired = false;
        }
    }
}

void begin() {
    pinMode(PIN_SW_LEFT,  INPUT_PULLUP);
    pinMode(PIN_SW_RIGHT, INPUT_PULLUP);
    // Seed so first press passes debounce immediately
    uint32_t t = millis() - DEBOUNCE_MS - 1;
    sL.releasedAt = sR.releasedAt = t;
}

void update() {
    uint32_t now = millis();
    bool rawL = rawRead(PIN_SW_LEFT);
    bool rawR = rawRead(PIN_SW_RIGHT);

    static uint32_t bothStart = 0;
    static bool     bothFired = false;

    if (rawL && rawR) {
        if (bothStart == 0) bothStart = now;
        if (!bothFired && (now - bothStart >= (uint32_t)BOTH_PRESS_MS)) {
            bothFired = true;
            emit(ButtonEvent::BOTH);
            // Absorb both buttons — suppress tap events on release
            sL.absorbed = true; sL.tapCount = 0;
            sR.absorbed = true; sR.tapCount = 0;
        }
    } else {
        if (!rawL && !rawR) {
            // Both fully released — safe to reset
            bothStart = 0;
            bothFired = false;
        }
    }

    // Always run both FSMs so release/absorption is properly handled
    processBtn(sL, PIN_SW_LEFT,  false);
    processBtn(sR, PIN_SW_RIGHT, true);
}

} // namespace MechSwitch
