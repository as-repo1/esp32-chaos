#ifndef POMODORO_TIMER_H
#define POMODORO_TIMER_H

#include <Arduino.h>

enum PomodoroState {
    POMO_IDLE = 0,
    POMO_WORK_RUNNING = 1,
    POMO_WORK_PAUSED = 2,
    POMO_BREAK_RUNNING = 3,
    POMO_BREAK_PAUSED = 4
};

class PomodoroEngine {
private:
    PomodoroState state = POMO_IDLE;
    
    // Duration configurations in seconds
    const unsigned long WORK_DURATION_SEC = 25 * 60; // 25 Minutes
    const unsigned long BREAK_DURATION_SEC = 5 * 60;  // 5 Minutes
    
    unsigned long remainingSeconds = 25 * 60;
    unsigned long lastTickMs = 0;
    
    int completedSessions = 0;
    bool alertTriggered = false;

public:
    PomodoroEngine() {}

    void init() {
        reset();
    }

    void update() {
        if (state == POMO_WORK_RUNNING || state == POMO_BREAK_RUNNING) {
            unsigned long now = millis();
            if (now - lastTickMs >= 1000) {
                lastTickMs = now;
                if (remainingSeconds > 0) {
                    remainingSeconds--;
                } else {
                    // Timer finished! Trigger alert and automatically swap phases
                    alertTriggered = true;
                    if (state == POMO_WORK_RUNNING) {
                        completedSessions++;
                        state = POMO_BREAK_PAUSED;
                        remainingSeconds = BREAK_DURATION_SEC;
                    } else {
                        state = POMO_IDLE;
                        remainingSeconds = WORK_DURATION_SEC;
                    }
                }
            }
        }
    }

    void startPause() {
        alertTriggered = false; // Acknowledge alert
        unsigned long now = millis();
        switch (state) {
            case POMO_IDLE:
            case POMO_WORK_PAUSED:
                state = POMO_WORK_RUNNING;
                lastTickMs = now;
                break;
            case POMO_WORK_RUNNING:
                state = POMO_WORK_PAUSED;
                break;
            case POMO_BREAK_PAUSED:
                state = POMO_BREAK_RUNNING;
                lastTickMs = now;
                break;
            case POMO_BREAK_RUNNING:
                state = POMO_BREAK_PAUSED;
                break;
        }
    }

    void reset() {
        alertTriggered = false;
        if (state == POMO_BREAK_RUNNING || state == POMO_BREAK_PAUSED) {
            // Switch back to work timer on long hold
            state = POMO_IDLE;
            remainingSeconds = WORK_DURATION_SEC;
        } else {
            state = POMO_IDLE;
            remainingSeconds = WORK_DURATION_SEC;
        }
    }

    void startBreakDirectly() {
        state = POMO_BREAK_PAUSED;
        remainingSeconds = BREAK_DURATION_SEC;
    }

    bool isRunning() const {
        return (state == POMO_WORK_RUNNING || state == POMO_BREAK_RUNNING);
    }

    bool isBreakMode() const {
        return (state == POMO_BREAK_RUNNING || state == POMO_BREAK_PAUSED);
    }

    bool isAlertActive() const {
        return alertTriggered;
    }

    void clearAlert() {
        alertTriggered = false;
    }

    PomodoroState getState() const {
        return state;
    }

    const char* getStateLabel() const {
        switch (state) {
            case POMO_IDLE:          return "READY [25M]";
            case POMO_WORK_RUNNING:  return "DEEP FOCUS";
            case POMO_WORK_PAUSED:   return "PAUSED";
            case POMO_BREAK_RUNNING: return "REST BREAK";
            case POMO_BREAK_PAUSED:  return "BREAK PAUSED";
            default:                 return "STANDBY";
        }
    }

    unsigned long getRemainingSeconds() const {
        return remainingSeconds;
    }

    void getFormattedTime(char* buffer, size_t maxLen) const {
        unsigned int mins = remainingSeconds / 60;
        unsigned int secs = remainingSeconds % 60;
        snprintf(buffer, maxLen, "%02u:%02u", mins, secs);
    }

    float getProgressRatio() const {
        unsigned long total = isBreakMode() ? BREAK_DURATION_SEC : WORK_DURATION_SEC;
        if (total == 0) return 0.0f;
        return 1.0f - ((float)remainingSeconds / (float)total);
    }

    int getCompletedSessions() const {
        return completedSessions;
    }
};

extern PomodoroEngine pomoEngine;

#endif // POMODORO_TIMER_H
