#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <Arduino.h>
#include "config.h"

enum InputEvent {
    EVENT_NONE = 0,
    EVENT_LEFT_TAP = 1,          // Cycle Mode (HOME -> FOCUS -> ATMOS -> SYS)
    EVENT_RIGHT_TAP = 2,         // Context-sensitive interact / toggle
    EVENT_LEFT_DOUBLE_TAP = 3,   // Double-tap Left: Instant Dim Blackout mode toggle!
    EVENT_RIGHT_DOUBLE_TAP = 4,  // Double-tap Right: Instant Theme rotation!
    EVENT_LEFT_HOLD = 5,         // Jump straight to HOME mode
    EVENT_RIGHT_HOLD = 6,        // Reset Pomodoro timer / Clear trend history
    EVENT_COMBO_PRESS = 7        // Toggle Night / Minimal Dim Focus mode
};

class WorkstationInputManager {
public:
    int pinLeft;
    int pinRight;

    bool lastLeftReading = HIGH;
    bool lastRightReading = HIGH;

    bool leftState = HIGH;
    bool rightState = HIGH;

    unsigned long leftDebounceTime = 0;
    unsigned long rightDebounceTime = 0;
    
    unsigned long leftPressStart = 0;
    unsigned long rightPressStart = 0;

    bool leftHoldFired = false;
    bool rightHoldFired = false;
    bool comboTriggered = false;

    // Double tap timing buffers
    bool leftWaitingDouble = false;
    unsigned long leftReleaseTime = 0;
    bool rightWaitingDouble = false;
    unsigned long rightReleaseTime = 0;

    // Telemetry Statistics for SYS mode
    unsigned long totalKeyPresses = 0;

    void begin(int pinL, int pinR) {
        pinLeft = pinL;
        pinRight = pinR;
        pinMode(pinLeft, INPUT_PULLUP);
        pinMode(pinRight, INPUT_PULLUP);
        leftState = digitalRead(pinLeft);
        rightState = digitalRead(pinRight);
        lastLeftReading = leftState;
        lastRightReading = rightState;
    }

    InputEvent update() {
        unsigned long currentMs = millis();
        bool readLeft = digitalRead(pinLeft);
        bool readRight = digitalRead(pinRight);

        // Check for double-tap window expiration (250ms)
        if (leftWaitingDouble && (currentMs - leftReleaseTime >= 250)) {
            leftWaitingDouble = false;
            return EVENT_LEFT_TAP;
        }
        if (rightWaitingDouble && (currentMs - rightReleaseTime >= 250)) {
            rightWaitingDouble = false;
            return EVENT_RIGHT_TAP;
        }

        // Debounce Left Switch
        if (readLeft != lastLeftReading) {
            leftDebounceTime = currentMs;
        }
        if ((currentMs - leftDebounceTime) > INPUT_DEBOUNCE_MS) {
            if (readLeft != leftState) {
                leftState = readLeft;
                if (leftState == LOW) { // Pressed
                    leftPressStart = currentMs;
                    leftHoldFired = false;
                    totalKeyPresses++;
                    if (leftWaitingDouble) {
                        leftWaitingDouble = false;
                        leftHoldFired = true;
                        return EVENT_LEFT_DOUBLE_TAP;
                    }
                } else { // Released
                    if (!leftHoldFired && !comboTriggered && (currentMs - leftPressStart < INPUT_HOLD_MS)) {
                        leftWaitingDouble = true;
                        leftReleaseTime = currentMs;
                    }
                }
            }
        }
        lastLeftReading = readLeft;

        // Debounce Right Switch
        if (readRight != lastRightReading) {
            rightDebounceTime = currentMs;
        }
        if ((currentMs - rightDebounceTime) > INPUT_DEBOUNCE_MS) {
            if (readRight != rightState) {
                rightState = readRight;
                if (rightState == LOW) { // Pressed
                    rightPressStart = currentMs;
                    rightHoldFired = false;
                    totalKeyPresses++;
                    if (rightWaitingDouble) {
                        rightWaitingDouble = false;
                        rightHoldFired = true;
                        return EVENT_RIGHT_DOUBLE_TAP;
                    }
                } else { // Released
                    if (!rightHoldFired && !comboTriggered && (currentMs - rightPressStart < INPUT_HOLD_MS)) {
                        rightWaitingDouble = true;
                        rightReleaseTime = currentMs;
                    }
                }
            }
        }
        lastRightReading = readRight;

        // Check Combo Press (Both switches held down simultaneously)
        if (leftState == LOW && rightState == LOW) {
            if (!comboTriggered && (currentMs - max(leftPressStart, rightPressStart) > 80)) {
                comboTriggered = true;
                leftHoldFired = true;
                rightHoldFired = true;
                leftWaitingDouble = false;
                rightWaitingDouble = false;
                return EVENT_COMBO_PRESS;
            }
        } else if (leftState == HIGH && rightState == HIGH) {
            comboTriggered = false;
        }

        // Check Long Holds if no combo occurred
        if (!comboTriggered) {
            if (leftState == LOW && !leftHoldFired && (currentMs - leftPressStart >= INPUT_HOLD_MS)) {
                leftHoldFired = true;
                leftWaitingDouble = false;
                return EVENT_LEFT_HOLD;
            }
            if (rightState == LOW && !rightHoldFired && (currentMs - rightPressStart >= INPUT_HOLD_MS)) {
                rightHoldFired = true;
                rightWaitingDouble = false;
                return EVENT_RIGHT_HOLD;
            }
        }

        return EVENT_NONE;
    }

    unsigned long getTotalKeyPresses() const {
        return totalKeyPresses;
    }
};

#endif // INPUT_MANAGER_H
