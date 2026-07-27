#ifndef DISPLAY_TFT_H
#define DISPLAY_TFT_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include "config.h"
#include "workstation_manager.h"
#include "sensors.h"
#include "pomodoro_timer.h"
#include "input_manager.h"

class TFTWorkstationDisplay {
private:
    // Explicit custom SPI constructor binding GPIO 13 (MOSI) and GPIO 14 (SCK)!
    Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS_PIN, TFT_DC_PIN, TFT_MOSI_PIN, TFT_SCLK_PIN, TFT_RST_PIN);
    
public:
    void begin() {
        SPI.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
        tft.initR(TFT_INIT_TAB);
        tft.setRotation(TFT_ROTATION);
        tft.fillScreen(NOTHING_BLACK);
        drawSplash();
    }

    void drawSplash() {
        tft.fillScreen(NOTHING_BLACK);
        // Geometric Corner Brackets
        tft.drawRect(4, 4, TFT_WIDTH - 8, TFT_HEIGHT - 8, NOTHING_DARKGRAY);
        tft.drawRect(6, 6, TFT_WIDTH - 12, TFT_HEIGHT - 12, NOTHING_WHITE);
        
        // Signature Nothing Crimson Red Recording / Status Dot
        tft.fillCircle(TFT_WIDTH / 2, 45, 8, NOTHING_RED);
        
        // Dot Matrix Styled Banner
        tft.setTextColor(NOTHING_WHITE);
        tft.setTextSize(2);
        int textX = (TFT_WIDTH - (7 * 12)) / 2;
        if (textX < 0) textX = 8;
        tft.setCursor(textX, 68);
        tft.print("NOTHING");
        
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_GRAY);
        tft.setCursor(14, 98);
        tft.print("STATION OS v2.0");
        
        tft.setCursor(20, 130);
        tft.print("INITIALIZING...");
    }

    void render(WorkstationManager& manager, WorkstationSensorManager& sensors, PomodoroEngine& pomo, WorkstationInputManager& inputs, const String& ipStr) {
        if (!manager.consumeRedrawFlag()) return; // Zero flicker: render only when state shifts or periodic timer expires

        tft.fillScreen(NOTHING_BLACK);

        bool dim = manager.isDimMode();
        uint16_t primaryColor = dim ? NOTHING_GRAY : NOTHING_WHITE;
        uint16_t borderAccent = dim ? NOTHING_BLACK : NOTHING_DARKGRAY;

        // 1. Executive Nothing OS Card Framing
        tft.drawRect(2, 2, TFT_WIDTH - 4, TFT_HEIGHT - 4, borderAccent);
        
        // Top Bar: Active Mode Title + Signature Red Dot Indicator
        tft.fillRect(4, 4, TFT_WIDTH - 8, 18, dim ? NOTHING_BLACK : NOTHING_WHITE);
        tft.setTextColor(dim ? NOTHING_WHITE : NOTHING_BLACK);
        tft.setTextSize(1);
        tft.setCursor(8, 9);
        tft.print(manager.getModeTitle());
        
        // Nothing Red Status Indicator in upper right header
        tft.fillCircle(TFT_WIDTH - 14, 13, 3, NOTHING_RED);

        // Render Active Mode Content
        WorkstationMode mode = manager.getMode();
        switch (mode) {
            case MODE_HOME:
                renderHomeCard(sensors, dim);
                break;
            case MODE_FOCUS:
                renderFocusCard(pomo, dim);
                break;
            case MODE_ATMOS:
                renderAtmosCard(sensors, manager.getAtmosView(), dim);
                break;
            case MODE_SYS:
                renderSysCard(manager, inputs, ipStr, dim);
                break;
        }

        // Bottom Navigation Tip Footer
        tft.setTextColor(NOTHING_GRAY);
        tft.setTextSize(1);
        tft.setCursor(6, TFT_HEIGHT - 14);
        if (mode == MODE_HOME)      tft.print("[R]:SWAP MET/IMP");
        else if (mode == MODE_FOCUS) tft.print("[R]:PAUSE  HOLD:RST");
        else if (mode == MODE_ATMOS) tft.print("[R]:SWAP PRES/TEMP");
        else if (mode == MODE_SYS)   tft.print("[R]:DIAGN  HOLD:CLR");
    }

private:
    void renderHomeCard(WorkstationSensorManager& sensors, bool dim) {
        // Digital Chronograph / Weather Hub
        tft.setTextColor(dim ? NOTHING_GRAY : NOTHING_WHITE);
        tft.setTextSize(1);
        tft.setCursor(10, 30);
        tft.print("AMBIENT CLIMATE");
        
        // Horizontal Dotted Grid Separator
        for (int x = 8; x < TFT_WIDTH - 8; x += 4) {
            tft.drawPixel(x, 40, NOTHING_GRAY);
        }

        // Temperature Card Readout
        char buf[32];
        tft.setTextSize(2);
        tft.setTextColor(NOTHING_WHITE);
        snprintf(buf, sizeof(buf), "%.1f %s", sensors.getTemperature(), sensors.getTempUnit());
        tft.setCursor(10, 48);
        tft.print(buf);

        // Humidity Sub-label
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_GRAY);
        snprintf(buf, sizeof(buf), "HUMIDITY: %.0f%% RH", sensors.getHumidity());
        tft.setCursor(10, 72);
        tft.print(buf);

        // Atmospheric Pressure Barometer Card
        for (int x = 8; x < TFT_WIDTH - 8; x += 4) {
            tft.drawPixel(x, 86, NOTHING_GRAY);
        }
        
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_WHITE);
        tft.setCursor(10, 94);
        tft.print("AIR PRESSURE:");
        
        tft.setTextSize(2);
        tft.setTextColor(NOTHING_GREEN);
        snprintf(buf, sizeof(buf), "%.0f hPa", sensors.getPressureHPa());
        tft.setCursor(10, 108);
        tft.print(buf);

        // Forecast badge
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_RED);
        tft.setCursor(10, 128);
        tft.print(sensors.getForecastString());
    }

    void renderFocusCard(PomodoroEngine& pomo, bool dim) {
        // Pomodoro Dot-Matrix Countdown
        tft.setTextColor(NOTHING_WHITE);
        tft.setTextSize(1);
        int labelX = (TFT_WIDTH - (strlen(pomo.getStateLabel()) * 6)) / 2;
        if (labelX < 0) labelX = 0;
        tft.setCursor(labelX, 32);
        tft.print(pomo.getStateLabel());

        // Giant Time Display
        char timeBuf[16];
        pomo.getFormattedTime(timeBuf, sizeof(timeBuf));
        tft.setTextSize(3);
        int timeX = (TFT_WIDTH - (strlen(timeBuf) * 18)) / 2;
        if (timeX < 0) timeX = 0;
        tft.setTextColor(pomo.isRunning() ? NOTHING_WHITE : NOTHING_GRAY);
        tft.setCursor(timeX, 55);
        tft.print(timeBuf);

        // Segmented Dot-Matrix Progress Bar
        int barWidth = TFT_WIDTH - 28;
        tft.drawRect(14, 90, barWidth, 12, NOTHING_GRAY);
        int fillPixels = (int)(pomo.getProgressRatio() * (barWidth - 4));
        if (fillPixels > barWidth - 4) fillPixels = barWidth - 4;
        if (fillPixels > 0) {
            tft.fillRect(16, 92, fillPixels, 8, NOTHING_RED);
        }

        // Stats summary
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_GRAY);
        char buf[32];
        snprintf(buf, sizeof(buf), "SESSIONS COMPLETED: %d", pomo.getCompletedSessions());
        tft.setCursor(8, 114);
        tft.print(buf);

        // Alert flash if time expired
        if (pomo.isAlertActive()) {
            tft.fillRect(10, 130, TFT_WIDTH - 20, 14, NOTHING_RED);
            tft.setTextColor(NOTHING_WHITE);
            tft.setCursor(14, 133);
            tft.print("TIME EXPIRED!");
        }
    }

    void renderAtmosCard(WorkstationSensorManager& sensors, AtmosView view, bool dim) {
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_WHITE);
        tft.setCursor(8, 28);
        tft.print(view == VIEW_PRESSURE ? "PRESSURE TREND (hPa)" : "TEMP HISTORY (Deg)");

        // Draw Axes for Graph
        int graphX = 14;
        int graphY = 44;
        int graphW = TFT_WIDTH - 28;
        int graphH = 70;
        tft.drawRect(graphX, graphY, graphW, graphH, NOTHING_GRAY);

        int count = sensors.getHistoryCount();
        if (count < 2) {
            tft.setCursor(24, 74);
            tft.setTextColor(NOTHING_GRAY);
            tft.print("SAMPLING...");
            return;
        }

        // Find min/max range in history array
        float minVal = 99999.0f;
        float maxVal = -99999.0f;
        for (int i = 0; i < count; i++) {
            float val = (view == VIEW_PRESSURE) ? sensors.getPressureSample(i) : sensors.getTempSample(i);
            if (val < minVal) minVal = val;
            if (val > maxVal) maxVal = val;
        }
        if (maxVal - minVal < 2.0f) {
            maxVal = minVal + 2.0f;
        }

        // Plot bars / line graph across viewport width
        int stepX = graphW / count;
        if (stepX < 1) stepX = 1;
        
        for (int i = 0; i < count - 1; i++) {
            float val1 = (view == VIEW_PRESSURE) ? sensors.getPressureSample(i) : sensors.getTempSample(i);
            float val2 = (view == VIEW_PRESSURE) ? sensors.getPressureSample(i + 1) : sensors.getTempSample(i + 1);
            
            int y1 = graphY + graphH - 2 - (int)(((val1 - minVal) / (maxVal - minVal)) * (graphH - 6));
            int y2 = graphY + graphH - 2 - (int)(((val2 - minVal) / (maxVal - minVal)) * (graphH - 6));
            int x1 = graphX + 2 + (i * stepX);
            int x2 = graphX + 2 + ((i + 1) * stepX);

            tft.drawLine(x1, y1, x2, y2, NOTHING_RED);
            tft.fillCircle(x2, y2, 1, NOTHING_WHITE);
        }

        // Show range metadata below graph
        char buf[32];
        tft.setTextColor(NOTHING_GRAY);
        snprintf(buf, sizeof(buf), "MIN:%.0f  MAX:%.0f", minVal, maxVal);
        tft.setCursor(14, 122);
        tft.print(buf);
    }

    void renderSysCard(WorkstationManager& manager, WorkstationInputManager& inputs, const String& ipStr, bool dim) {
        tft.setTextSize(1);
        tft.setTextColor(NOTHING_WHITE);
        tft.setCursor(8, 28);
        tft.print("SYSTEM TELEMETRY");

        for (int x = 8; x < TFT_WIDTH - 8; x += 4) {
            tft.drawPixel(x, 38, NOTHING_GRAY);
        }

        char buf[48];
        tft.setTextColor(NOTHING_GRAY);
        tft.setCursor(8, 46);  tft.print("CPU FQ: 240 MHz Dual");
        
        snprintf(buf, sizeof(buf), "RAM   : %lu KB Free", ESP.getFreeHeap() / 1024);
        tft.setCursor(8, 62);  tft.print(buf);
        
        snprintf(buf, sizeof(buf), "RSSI  : %d dBm", WiFi.RSSI());
        tft.setCursor(8, 78);  tft.print(buf);
        
        snprintf(buf, sizeof(buf), "KEYS  : %lu Taps", inputs.getTotalKeyPresses());
        tft.setCursor(8, 94);  tft.print(buf);

        char upBuf[32];
        manager.getUptimeFormatted(upBuf, sizeof(upBuf));
        snprintf(buf, sizeof(buf), "UPTIME: %s", upBuf);
        tft.setCursor(8, 110); tft.print(buf);

        tft.setTextColor(NOTHING_RED);
        tft.setCursor(8, 126); tft.print(ipStr.c_str());
    }
};

extern TFTWorkstationDisplay tftDisplay;

#endif // DISPLAY_TFT_H
