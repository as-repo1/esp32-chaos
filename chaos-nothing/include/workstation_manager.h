#ifndef WORKSTATION_MANAGER_H
#define WORKSTATION_MANAGER_H

#include <Arduino.h>
#include "config.h"
#include "input_manager.h"
#include "sensors.h"
#include "pomodoro_timer.h"
#include "theme.h"

enum WorkstationMode {
    MODE_HOME = 0,     // Digital Chrono + Room Temp/Humidity/hPa Climate
    MODE_FOCUS = 1,    // Dot-Matrix Pomodoro Deep Focus Timer
    MODE_ATMOS = 2,    // Barometric Pressure & Weather Trend Radar
    MODE_SYS = 3       // System Cyber-Diagnostics & Theme Selector Cards
};

enum AtmosView {
    VIEW_PRESSURE = 0,
    VIEW_TEMPERATURE = 1
};

class WorkstationManager {
private:
    WorkstationMode currentMode = MODE_HOME;
    AtmosView atmosView = VIEW_PRESSURE;
    bool dimFocusMode = false;
    bool fullRedrawRequired = true;
    
    unsigned long bootTimeMs = 0;

public:
    WorkstationManager() {}

    void init() {
        bootTimeMs = millis();
        fullRedrawRequired = true;
    }

    void handleInput(InputEvent event) {
        if (event == EVENT_NONE) return;

        switch (event) {
            case EVENT_LEFT_TAP:
                // Cycle between the 4 executive workstation modes
                currentMode = (WorkstationMode)(((int)currentMode + 1) % 4);
                fullRedrawRequired = true;
                break;

            case EVENT_RIGHT_TAP:
                // Context-sensitive interaction
                if (currentMode == MODE_HOME) {
                    sensorManager.toggleUnits(); // Swap Metric (°C/m) & Imperial (°F/ft)
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_FOCUS) {
                    pomoEngine.startPause();
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_ATMOS) {
                    atmosView = (atmosView == VIEW_PRESSURE) ? VIEW_TEMPERATURE : VIEW_PRESSURE;
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_SYS) {
                    // Tap right switch in SYSTEM card to cycle through Themes!
                    themeManager.cycleTheme();
                    fullRedrawRequired = true;
                }
                break;

            case EVENT_LEFT_DOUBLE_TAP:
                // Double tap Left: Instantly toggle Dim Focus blackout mode!
                dimFocusMode = !dimFocusMode;
                fullRedrawRequired = true;
                break;

            case EVENT_RIGHT_DOUBLE_TAP:
                // Double tap Right: Instantly cycle active Workstation Theme from ANY card!
                themeManager.cycleTheme();
                fullRedrawRequired = true;
                break;

            case EVENT_RIGHT_HOLD:
                // Hold gestures for resets & diagnostics
                if (currentMode == MODE_FOCUS) {
                    pomoEngine.reset();
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_ATMOS) {
                    sensorManager.clearHistory();
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_HOME) {
                    // Quick jump to Focus break timer
                    currentMode = MODE_FOCUS;
                    pomoEngine.startBreakDirectly();
                    fullRedrawRequired = true;
                } else if (currentMode == MODE_SYS) {
                    sensorManager.pollSensors();
                    fullRedrawRequired = true;
                }
                break;

            case EVENT_LEFT_HOLD:
                // Quick jump to HOME climate dashboard from anywhere
                currentMode = MODE_HOME;
                fullRedrawRequired = true;
                break;

            case EVENT_COMBO_PRESS:
                // Toggle Night / Dim Focus blackout mode
                dimFocusMode = !dimFocusMode;
                fullRedrawRequired = true;
                break;
                
            default:
                break;
        }
    }

    WorkstationMode getMode() const { return currentMode; }
    AtmosView getAtmosView() const { return atmosView; }
    bool isDimMode() const { return dimFocusMode; }

    const char* getModeTitle() const {
        switch (currentMode) {
            case MODE_HOME:  return "CLIMATE HUB";
            case MODE_FOCUS: return "POMODORO FOCUS";
            case MODE_ATMOS: return "ATMOS RADAR";
            case MODE_SYS:   return "CYBER DIAGNOSTIC";
            default:         return "NOTHING STATION";
        }
    }

    bool consumeRedrawFlag() {
        if (fullRedrawRequired) {
            fullRedrawRequired = false;
            return true;
        }
        return false;
    }

    void forceRedraw() {
        fullRedrawRequired = true;
    }

    void getUptimeFormatted(char* buffer, size_t maxLen) const {
        unsigned long sec = millis() / 1000;
        unsigned int hours = sec / 3600;
        unsigned int mins = (sec % 3600) / 60;
        unsigned int secs = sec % 60;
        snprintf(buffer, maxLen, "%02u:%02u:%02u", hours, mins, secs);
    }
};

extern WorkstationManager stationManager;

#endif // WORKSTATION_MANAGER_H
