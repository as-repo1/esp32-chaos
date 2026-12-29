#ifndef DISPLAY_OLED_H
#define DISPLAY_OLED_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"
#include "workstation_manager.h"
#include "sensors.h"
#include "pomodoro_timer.h"

class OLEDTelemetryBanner {
private:
    Adafruit_SSD1306 display;

public:
    OLEDTelemetryBanner() : display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1) {}

    bool begin() {
        Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
        if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
            Serial.println(F("[WARNING] OLED SSD1306 initialization failed on I2C."));
            return false;
        }
        display.clearDisplay();
        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(1);
        display.setCursor(12, 24);
        display.print("NOTHING TELEMETRY");
        display.display();
        return true;
    }

    void clear() {
        display.clearDisplay();
    }

    void show() {
        display.display();
    }

    void renderTelemetry(WorkstationManager& manager, WorkstationSensorManager& sensors, PomodoroEngine& pomo, const String& ipStr) {
        clear();

        // Top Row: System Uptime & Active Mode Indicator
        char upBuf[16];
        manager.getUptimeFormatted(upBuf, sizeof(upBuf));
        char topBuf[32];
        snprintf(topBuf, sizeof(topBuf), "UP:%s [%s]", upBuf, getShortModeLabel(manager.getMode()));
        display.setCursor(0, 0);
        display.print(topBuf);

        // Dotted Divider Line
        for (int x = 0; x < SCREEN_WIDTH; x += 3) {
            display.drawPixel(x, 11, SSD1306_WHITE);
        }

        // Middle Card: Network IP & Connection Status
        display.setCursor(0, 16);
        display.print("NET: ");
        if (ipStr.length() > 0 && ipStr != "0.0.0.0") {
            display.print(ipStr);
        } else {
            display.print("STANDALONE/OFF");
        }

        // Lower Middle: Climate Sensor Barometer Summary
        display.setCursor(0, 30);
        char climBuf[32];
        snprintf(climBuf, sizeof(climBuf), "AIR: %.1f%s | %.0f hPa", sensors.getTemperature(), sensors.getTempUnit(), sensors.getPressureHPa());
        display.print(climBuf);

        // Bottom Footer: Active Workstation State or Pomodoro Progress
        display.fillRect(0, 52, SCREEN_WIDTH, 12, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
        display.setCursor(2, 54);

        if (pomo.isRunning() || pomo.isBreakMode()) {
            char timeBuf[16];
            pomo.getFormattedTime(timeBuf, sizeof(timeBuf));
            char pomoBuf[32];
            snprintf(pomoBuf, sizeof(pomoBuf), "POMO: %s [%s]", pomo.getStateLabel(), timeBuf);
            display.print(pomoBuf);
        } else {
            display.print("STATUS: ONLINE [NOTHING]");
        }
        display.setTextColor(SSD1306_WHITE);

        show();
    }

private:
    const char* getShortModeLabel(WorkstationMode mode) const {
        switch (mode) {
            case MODE_HOME:  return "HOM";
            case MODE_FOCUS: return "FOC";
            case MODE_ATMOS: return "ATM";
            case MODE_SYS:   return "SYS";
            default:         return "OS";
        }
    }
};

extern OLEDTelemetryBanner oledDisplay;

#endif // DISPLAY_OLED_H
