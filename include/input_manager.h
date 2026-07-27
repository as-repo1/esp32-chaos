#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <Arduino.h>
#include "config.h"

enum InputState {
    INPUT_NONE = 0,
    INPUT_LEFT_PRESSED = 1,
    INPUT_RIGHT_PRESSED = 2,
    INPUT_LEFT_HELD = 3,
    INPUT_RIGHT_HELD = 4,
    INPUT_COMBO_PRESSED = 5 // Both pressed simultaneously
};

class GameInputManager {
public:
    int pinLeft;
    int pinRight;

    bool lastLeftState = HIGH;
    bool lastRightState = HIGH;

    unsigned long leftDebounceTime = 0;
    unsigned long rightDebounceTime = 0;
    
    unsigned long leftPressTime = 0;
    unsigned long rightPressTime = 0;
    
    unsigned long lastLeftRepeatTime = 0;
    unsigned long lastRightRepeatTime = 0;

    bool leftActive = false;
    bool rightActive = false;
    
    bool comboTriggered = false;

    void begin(int pinL, int pinR) {
        pinLeft = pinL;
        pinRight = pinR;
        pinMode(pinLeft, INPUT_PULLUP);
        pinMode(pinRight, INPUT_PULLUP);
        lastLeftState = digitalRead(pinLeft);
        lastRightState = digitalRead(pinRight);
    }

    InputState update() {
        unsigned long currentMs = millis();
        bool readLeft = digitalRead(pinLeft);
        bool readRight = digitalRead(pinRight);

        // Debounce Left
        if (readLeft != lastLeftState) {
            leftDebounceTime = currentMs;
        }
        if ((currentMs - leftDebounceTime) > INPUT_DEBOUNCE_MS) {
            if (readLeft != leftActive) {
                leftActive = readLeft;
                if (leftActive == LOW) { // Pressed
                    leftPressTime = currentMs;
                    lastLeftRepeatTime = currentMs;
                }
            }
        }
        lastLeftState = readLeft;

        // Debounce Right
        if (readRight != lastRightState) {
            rightDebounceTime = currentMs;
        }
        if ((currentMs - rightDebounceTime) > INPUT_DEBOUNCE_MS) {
            if (readRight != rightActive) {
                rightActive = readRight;
                if (rightActive == LOW) { // Pressed
                    rightPressTime = currentMs;
                    lastRightRepeatTime = currentMs;
                }
            }
        }
        lastRightState = readRight;

        // Combo check (Both held)
        if (leftActive == LOW && rightActive == LOW) {
            if (!comboTriggered && (currentMs - max(leftPressTime, rightPressTime) > 50)) {
                comboTriggered = true;
                return INPUT_COMBO_PRESSED;
            }
        } else {
            comboTriggered = false;
        }

        if (comboTriggered) return INPUT_NONE; // Suppress single inputs if combo is active

        // Left Actions
        if (leftActive == LOW) {
            if (currentMs - lastLeftRepeatTime > INPUT_REPEAT_MS) {
                lastLeftRepeatTime = currentMs;
                return INPUT_LEFT_HELD;
            }
            if (currentMs == leftPressTime) { // Just pressed this frame
                return INPUT_LEFT_PRESSED;
            }
        }

        // Right Actions
        if (rightActive == LOW) {
            if (currentMs - lastRightRepeatTime > INPUT_REPEAT_MS) {
                lastRightRepeatTime = currentMs;
                return INPUT_RIGHT_HELD;
            }
            if (currentMs == rightPressTime) { // Just pressed this frame
                return INPUT_RIGHT_PRESSED;
            }
        }

        return INPUT_NONE;
    }
};

#endif // INPUT_MANAGER_H
