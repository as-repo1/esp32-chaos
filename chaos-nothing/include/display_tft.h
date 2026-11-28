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
#include "theme.h"

class TFTWorkstationDisplay {
private:
    // Explicit custom SPI constructor binding GPIO 13 (MOSI) and GPIO 14 (SCK)!
    Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS_PIN, TFT_DC_PIN, TFT_MOSI_PIN, TFT_SCLK_PIN, TFT_RST_PIN);
    
    // State trackers for zero-flicker smart rendering
    WorkstationMode lastRenderedMode = (WorkstationMode)-1;
    PomodoroState lastPomoState = (PomodoroState)-1;
    AtmosView lastAtmosView = (AtmosView)-1;
    WorkstationTheme lastRenderedTheme = (WorkstationTheme)-1;
    bool lastDimState = false;
    bool forceFullRepaint = true;
    
    // Value caches to eliminate redundant SPI pixel drawing
    unsigned long lastRenderedPomoSec = 999999;
    int lastCompletedSessions = -1;
    float lastRenderedTemp = -999.0f;
    float lastRenderedHum = -999.0f;
    float lastRenderedPres = -999.0f;

public:
    void begin() {
        SPI.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
        tft.initR(TFT_INIT_TAB);
        tft.setRotation(TFT_ROTATION);
        tft.fillScreen(0x0000); // Boot black
        drawSplash();
    }

    void drawSplash() {
        tft.fillScreen(0x0000);
        // Geometric Corner Brackets
        tft.drawRect(4, 4, TFT_WIDTH - 8, TFT_HEIGHT - 8, 0x39E7);
        tft.drawRect(6, 6, TFT_WIDTH - 12, TFT_HEIGHT - 12, 0xFFFF);
        
        // Signature Nothing Crimson Red Status Dot
        tft.fillCircle(TFT_WIDTH / 2, 45, 8, 0xE000);
        
        // Dot Matrix Styled Banner
        tft.setTextColor(0xFFFF);
        tft.setTextSize(2);
        int textX = (TFT_WIDTH - (7 * 12)) / 2;
        if (textX < 0) textX = 8;
        tft.setCursor(textX, 68);
        tft.print("NOTHING");
        
        tft.setTextSize(1);
        tft.setTextColor(0x7BEF);
        tft.setCursor(14, 98);
        tft.print("STATION OS v2.1");
        
        tft.setCursor(20, 130);
        tft.print("INITIALIZING...");
    }

    void forceLayoutRefresh() {
        forceFullRepaint = true;
    }

    void render(WorkstationManager& manager, WorkstationSensorManager& sensors, PomodoroEngine& pomo, WorkstationInputManager& inputs, const String& ipStr) {
        if (!manager.consumeRedrawFlag()) return;

        WorkstationMode currentMode = manager.getMode();
        bool dim = manager.isDimMode();
        PomodoroState currentPomoState = pomo.getState();
        AtmosView currentAtmosView = manager.getAtmosView();
        WorkstationTheme curTheme = themeManager.getTheme();
        ThemePalette pal = themeManager.getPalette();

        // Check if layout, theme, or major view state changed
        bool fullLayoutDraw = (currentMode != lastRenderedMode) || 
                              (dim != lastDimState) || 
                              (curTheme != lastRenderedTheme) ||
                              (currentMode == MODE_FOCUS && currentPomoState != lastPomoState) ||
                              (currentMode == MODE_ATMOS && currentAtmosView != lastAtmosView) ||
                              forceFullRepaint;

        if (fullLayoutDraw) {
            tft.fillScreen(pal.bg);
            lastRenderedMode = currentMode;
            lastDimState = dim;
            lastRenderedTheme = curTheme;
            lastPomoState = currentPomoState;
            lastAtmosView = currentAtmosView;
            forceFullRepaint = false;
            
            // Invalidate numerical caches to force re-printing over new background
            lastRenderedPomoSec = 999999;
            lastCompletedSessions = -1;
            lastRenderedTemp = -999.0f;
            lastRenderedHum = -999.0f;
            lastRenderedPres = -999.0f;

            uint16_t borderAccent = dim ? pal.bg : pal.border;
            
            // Executive Card Framing
            tft.drawRect(2, 2, TFT_WIDTH - 4, TFT_HEIGHT - 4, borderAccent);
            
            // Top Bar: Active Mode Title + Signature Theme Dot Indicator
            tft.fillRect(4, 4, TFT_WIDTH - 8, 18, dim ? pal.bg : pal.fg);
            tft.setTextColor(dim ? pal.fg : pal.bg, dim ? pal.bg : pal.fg);
            tft.setTextSize(1);
            tft.setCursor(8, 9);
            tft.print(manager.getModeTitle());
            
            // Accent indicator dot in top right header
            tft.fillCircle(TFT_WIDTH - 14, 13, 3, pal.accent);

            // Bottom Navigation Tip Footer
            tft.setTextColor(pal.secondary, pal.bg);
            tft.setTextSize(1);
            tft.setCursor(6, TFT_HEIGHT - 14);
            if (currentMode == MODE_HOME)      tft.print("[R]:SWAP MET/IMP  ");
            else if (currentMode == MODE_FOCUS) tft.print("[R]:PAUSE HOLD:RST");
            else if (currentMode == MODE_ATMOS) tft.print("[R]:SWAP PRES/TEMP");
            else if (currentMode == MODE_SYS)   tft.print("[R]:CYCLE THEMES  ");
        }

        // Render Active Mode Content with Zero Flicker (using pal.bg as character background erase!)
        switch (currentMode) {
            case MODE_HOME:
                renderHomeCard(sensors, pal, dim, fullLayoutDraw);
                break;
            case MODE_FOCUS:
                renderFocusCard(pomo, pal, dim, fullLayoutDraw);
                break;
            case MODE_ATMOS:
                renderAtmosCard(sensors, currentAtmosView, pal, dim, fullLayoutDraw);
                break;
            case MODE_SYS:
                renderSysCard(manager, inputs, ipStr, pal, dim, fullLayoutDraw);
                break;
        }
    }

private:
    void renderHomeCard(WorkstationSensorManager& sensors, const ThemePalette& pal, bool dim, bool fullLayout) {
        if (fullLayout) {
            tft.setTextColor(dim ? pal.secondary : pal.fg, pal.bg);
            tft.setTextSize(1);
            tft.setCursor(10, 30);
            tft.print("AMBIENT CLIMATE");
            
            for (int x = 8; x < TFT_WIDTH - 8; x += 4) {
                tft.drawPixel(x, 40, pal.secondary);
                tft.drawPixel(x, 86, pal.secondary);
            }
            
            tft.setTextColor(pal.fg, pal.bg);
            tft.setCursor(10, 94);
            tft.print("AIR PRESSURE:");
        }

        float t = sensors.getTemperature();
        float h = sensors.getHumidity();
        float p = sensors.getPressureHPa();

        if (fullLayout || t != lastRenderedTemp) {
            lastRenderedTemp = t;
            char buf[32];
            tft.setTextSize(2);
            tft.setTextColor(pal.fg, pal.bg);
            snprintf(buf, sizeof(buf), "%-5.1f %s  ", t, sensors.getTempUnit());
            tft.setCursor(10, 48);
            tft.print(buf);
        }

        if (fullLayout || h != lastRenderedHum) {
            lastRenderedHum = h;
            char buf[32];
            tft.setTextSize(1);
            tft.setTextColor(pal.secondary, pal.bg);
            snprintf(buf, sizeof(buf), "HUMIDITY: %-3.0f%% RH ", h);
            tft.setCursor(10, 72);
            tft.print(buf);
        }

        if (fullLayout || p != lastRenderedPres) {
            lastRenderedPres = p;
            char buf[32];
            tft.setTextSize(2);
            tft.setTextColor(pal.highlight, pal.bg);
            snprintf(buf, sizeof(buf), "%-5.0f hPa", p);
            tft.setCursor(10, 108);
            tft.print(buf);

            tft.setTextSize(1);
            tft.setTextColor(pal.accent, pal.bg);
            tft.setCursor(10, 128);
            tft.print(sensors.getForecastString());
            tft.print("       ");
        }
    }

    void renderFocusCard(PomodoroEngine& pomo, const ThemePalette& pal, bool dim, bool fullLayout) {
        if (fullLayout) {
            tft.setTextColor(pal.fg, pal.bg);
            tft.setTextSize(1);
            const char* label = pomo.getStateLabel();
            int labelX = (TFT_WIDTH - (strlen(label) * 6)) / 2;
            if (labelX < 0) labelX = 0;
            tft.fillRect(8, 30, TFT_WIDTH - 16, 12, pal.bg);
            tft.setCursor(labelX, 32);
            tft.print(label);

            int barWidth = TFT_WIDTH - 28;
            tft.drawRect(14, 90, barWidth, 12, pal.secondary);
            tft.fillRect(15, 91, barWidth - 2, 10, pal.bg);
        }

        unsigned long curSec = pomo.getRemainingSeconds();
        if (fullLayout || curSec != lastRenderedPomoSec) {
            lastRenderedPomoSec = curSec;

            char timeBuf[16];
            pomo.getFormattedTime(timeBuf, sizeof(timeBuf));
            tft.setTextSize(3);
            int timeX = (TFT_WIDTH - (strlen(timeBuf) * 18)) / 2;
            if (timeX < 0) timeX = 0;
            tft.setTextColor(pomo.isRunning() ? pal.fg : pal.secondary, pal.bg);
            tft.setCursor(timeX, 55);
            tft.print(timeBuf);

            int barWidth = TFT_WIDTH - 28;
            int maxFill = barWidth - 4;
            int fillPixels = (int)(pomo.getProgressRatio() * maxFill);
            if (fillPixels > maxFill) fillPixels = maxFill;
            if (fillPixels < 0) fillPixels = 0;

            if (fillPixels > 0) {
                tft.fillRect(16, 92, fillPixels, 8, pal.accent);
            }
            if (fillPixels < maxFill) {
                tft.fillRect(16 + fillPixels, 92, maxFill - fillPixels, 8, pal.bg);
            }
        }

        int sessions = pomo.getCompletedSessions();
        if (fullLayout || sessions != lastCompletedSessions) {
            lastCompletedSessions = sessions;
            tft.setTextSize(1);
            tft.setTextColor(pal.secondary, pal.bg);
            char buf[32];
            snprintf(buf, sizeof(buf), "SESSIONS COMPLETED: %-2d", sessions);
            tft.setCursor(8, 114);
            tft.print(buf);
        }

        if (pomo.isAlertActive()) {
            tft.fillRect(10, 130, TFT_WIDTH - 20, 14, pal.accent);
            tft.setTextColor(pal.bg);
            tft.setCursor(14, 133);
            tft.print("TIME EXPIRED!   ");
        } else if (fullLayout) {
            tft.fillRect(10, 130, TFT_WIDTH - 20, 14, pal.bg);
        }
    }

    void renderAtmosCard(WorkstationSensorManager& sensors, AtmosView view, const ThemePalette& pal, bool dim, bool fullLayout) {
        if (!fullLayout) return;

        tft.setTextSize(1);
        tft.setTextColor(pal.fg, pal.bg);
        tft.setCursor(8, 28);
        tft.print(view == VIEW_PRESSURE ? "PRESSURE TREND (hPa) " : "TEMP HISTORY (Deg)    ");

        int graphX = 14;
        int graphY = 44;
        int graphW = TFT_WIDTH - 28;
        int graphH = 70;
        tft.drawRect(graphX, graphY, graphW, graphH, pal.secondary);
        tft.fillRect(graphX + 1, graphY + 1, graphW - 2, graphH - 2, pal.bg);

        int count = sensors.getHistoryCount();
        if (count < 2) {
            tft.setCursor(24, 74);
            tft.setTextColor(pal.secondary, pal.bg);
            tft.print("SAMPLING...        ");
            return;
        }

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

        int stepX = (graphW - 4) / count;
        if (stepX < 1) stepX = 1;
        
        for (int i = 0; i < count - 1; i++) {
            float val1 = (view == VIEW_PRESSURE) ? sensors.getPressureSample(i) : sensors.getTempSample(i);
            float val2 = (view == VIEW_PRESSURE) ? sensors.getPressureSample(i + 1) : sensors.getTempSample(i + 1);
            
            int y1 = graphY + graphH - 4 - (int)(((val1 - minVal) / (maxVal - minVal)) * (graphH - 8));
            int y2 = graphY + graphH - 4 - (int)(((val2 - minVal) / (maxVal - minVal)) * (graphH - 8));
            int x1 = graphX + 2 + (i * stepX);
            int x2 = graphX + 2 + ((i + 1) * stepX);

            tft.drawLine(x1, y1, x2, y2, pal.accent);
            tft.fillCircle(x2, y2, 1, pal.fg);
        }

        char buf[32];
        tft.setTextColor(pal.secondary, pal.bg);
        snprintf(buf, sizeof(buf), "MIN:%-4.0f MAX:%-4.0f", minVal, maxVal);
        tft.setCursor(14, 122);
        tft.print(buf);
    }

    void renderSysCard(WorkstationManager& manager, WorkstationInputManager& inputs, const String& ipStr, const ThemePalette& pal, bool dim, bool fullLayout) {
        if (fullLayout) {
            tft.setTextSize(1);
            tft.setTextColor(pal.fg, pal.bg);
            tft.setCursor(8, 28);
            tft.print("SYSTEM & THEMES     ");

            for (int x = 8; x < TFT_WIDTH - 8; x += 4) {
                tft.drawPixel(x, 38, pal.secondary);
            }

            tft.setTextColor(pal.secondary, pal.bg);
            tft.setCursor(8, 44);  tft.print("CPU FQ: 240 MHz Dual");
            
            tft.setTextColor(pal.accent, pal.bg);
            tft.setCursor(8, 126); tft.print(ipStr.c_str());
        }

        char buf[48];
        tft.setTextColor(pal.secondary, pal.bg);
        
        snprintf(buf, sizeof(buf), "RAM   : %lu KB Free   ", ESP.getFreeHeap() / 1024);
        tft.setCursor(8, 60);  tft.print(buf);
        
        snprintf(buf, sizeof(buf), "RSSI  : %d dBm      ", WiFi.RSSI());
        tft.setCursor(8, 76);  tft.print(buf);
        
        char upBuf[32];
        manager.getUptimeFormatted(upBuf, sizeof(upBuf));
        snprintf(buf, sizeof(buf), "UPTIME: %s  ", upBuf);
        tft.setCursor(8, 92);  tft.print(buf);

        tft.setTextColor(pal.highlight, pal.bg);
        snprintf(buf, sizeof(buf), "THEME : %s      ", pal.name);
        tft.setCursor(8, 110); tft.print(buf);
    }
};

extern TFTWorkstationDisplay tftDisplay;

#endif // DISPLAY_TFT_H
