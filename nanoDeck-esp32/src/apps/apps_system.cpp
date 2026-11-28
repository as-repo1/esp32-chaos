#include "apps_system.h"
#include <qrcode.h>
#include "../display/display_manager.h"
#include "../storage/storage_manager.h"
#include <WiFi.h>
#include <time.h>
#include <cmath>

// ══════════════════════════════════════════════════════════════════════════════
// AppClock
// ══════════════════════════════════════════════════════════════════════════════
static const char* FACE_NAMES[] = {
    "Modern", "Analog", "Aviator", "Radial", "Terminal", "Dashboard", "Matrix", "Word Clock",
    "F-91 Retro", "Royale World", "Square 5600", "Gold Databank", "Diver 200M"
};

void AppClock::onButtonLeft(bool isHold) {
    if (isHold) _face = (_face + FACE_COUNT - 1) % FACE_COUNT;
    else        _face = (_face + 1) % FACE_COUNT;
    char msg[32];
    snprintf(msg, sizeof(msg), "Face: %s", FACE_NAMES[_face]);
    DisplayManager::showToast(msg, 1800);
}

void AppClock::onButtonRight(bool isLong) {
    _face = (_face + 1) % FACE_COUNT;
    char msg[32];
    snprintf(msg, sizeof(msg), "Face: %s", FACE_NAMES[_face]);
    DisplayManager::showToast(msg, 1800);
}

void AppClock::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Clock: %s", FACE_NAMES[_face]);
    DisplayManager::drawHeader(hdr);

    struct tm ti;
    if (!getLocalTime(&ti, 0)) {
        spr.setTextSize(2);
        spr.setTextColor(T.dim);
        spr.drawString("NTP Sync...", 16, 60);
        return;
    }

    // High precision fractional seconds for buttery smooth 60 FPS movement
    uint32_t nowMs = millis();
    if (ti.tm_sec != _lastSec) {
        _lastSec = ti.tm_sec;
        _lastSecChangeMs = nowMs;
    }
    float subSec = (nowMs - _lastSecChangeMs) / 1000.0f;
    if (subSec > 1.0f) subSec = 1.0f;
    float smoothSec = ti.tm_sec + subSec;
    float smoothMin = ti.tm_min + smoothSec / 60.0f;
    float smoothHour = (ti.tm_hour % 12) + smoothMin / 60.0f;

    // Environmental temperature formatting helper
    float tempVal = g_cfg.tempUnitF ? (g_sensor.temperature * 1.8f + 32.0f) : g_sensor.temperature;
    const char* tempUnitStr = g_cfg.tempUnitF ? "F" : "C";

    if (_face == 0) {
        // ── Face 0: Modern Cyber Digital ─────────────────────────────────────
        char timeBuf[12];
        if (g_cfg.clock12h) {
            uint8_t h12 = (ti.tm_hour % 12 == 0) ? 12 : (ti.tm_hour % 12);
            snprintf(timeBuf, sizeof(timeBuf), "%d:%02d", h12, ti.tm_min);
        } else {
            snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
        }

        spr.setTextSize(3);
        spr.setTextColor(T.primary);
        int16_t tw = strlen(timeBuf) * 18;
        spr.drawString(timeBuf, (TFT_W - tw) / 2 - 8, 26);

        char secBuf[8];
        snprintf(secBuf, sizeof(secBuf), ":%02d", ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString(secBuf, (TFT_W + tw) / 2 - 6, 32);

        if (g_cfg.clock12h) {
            spr.setTextSize(1);
            spr.setTextColor(T.accent);
            spr.drawString(ti.tm_hour >= 12 ? "PM" : "AM", (TFT_W + tw) / 2 - 4, 22);
        }

        // Smooth Sub-second Progress Bar
        DisplayManager::drawProgressBar(8, 58, TFT_W - 16, 5, smoothSec / 60.0f, T.primary);

        // Full Date Card
        DisplayManager::drawCard(6, 68, TFT_W - 12, 38, nullptr);
        char dateBuf[24];
        const char* days[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
        snprintf(dateBuf, sizeof(dateBuf), "%s", days[ti.tm_wday]);
        spr.setTextSize(1);
        spr.setTextColor(T.text);
        spr.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 74);

        char dmy[24];
        snprintf(dmy, sizeof(dmy), "%02d / %02d / %04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        spr.setTextColor(T.dim);
        spr.drawString(dmy, (TFT_W - strlen(dmy) * 6) / 2, 88);

        // Live Sensor Pill
        char sens[32];
        snprintf(sens, sizeof(sens), "%.1f %s  |  %.0f%% RH", tempVal, tempUnitStr, g_sensor.humidity);
        spr.fillRoundRect(6, 114, TFT_W - 12, 22, 3, T.surface);
        spr.drawRoundRect(6, 114, TFT_W - 12, 22, 3, T.secondary);
        spr.setTextColor(T.secondary);
        spr.drawString(sens, (TFT_W - strlen(sens) * 6) / 2, 121);

    } else if (_face == 1) {
        // ── Face 1: Precision Luxury Analog (Smooth 60 FPS Sweeping Hands) ────
        const int16_t cx = TFT_W / 2, cy = 82, r = 48;

        spr.fillCircle(cx, cy, r, T.surface);
        spr.drawCircle(cx, cy, r, T.dim);
        spr.drawCircle(cx, cy, r - 1, T.secondary);

        // 12 Hour Ticks
        for (int i = 0; i < 12; i++) {
            float a = i * (6.2831853f / 12.0f);
            int16_t len = (i % 3 == 0) ? 6 : 3;
            int16_t x1 = cx + (int16_t)((r - len - 2) * sinf(a));
            int16_t y1 = cy - (int16_t)((r - len - 2) * cosf(a));
            int16_t x2 = cx + (int16_t)((r - 2) * sinf(a));
            int16_t y2 = cy - (int16_t)((r - 2) * cosf(a));
            spr.drawLine(x1, y1, x2, y2, (i % 3 == 0) ? T.primary : T.dim);
        }

        // Smooth Hour Hand
        float ha = smoothHour * (6.2831853f / 12.0f);
        int16_t hx = cx + (int16_t)(24 * sinf(ha));
        int16_t hy = cy - (int16_t)(24 * cosf(ha));
        spr.drawLine(cx, cy, hx, hy, T.primary);
        spr.drawLine(cx + 1, cy, hx + 1, hy, T.primary);
        spr.drawLine(cx - 1, cy, hx - 1, hy, T.primary);

        // Smooth Minute Hand
        float ma = smoothMin * (6.2831853f / 60.0f);
        int16_t mx = cx + (int16_t)(36 * sinf(ma));
        int16_t my = cy - (int16_t)(36 * cosf(ma));
        spr.drawLine(cx, cy, mx, my, T.text);
        spr.drawLine(cx + 1, cy, mx + 1, my, T.text);

        // Smooth 60 FPS Sweeping Second Hand with Counterbalance Tail
        float sa = smoothSec * (6.2831853f / 60.0f);
        int16_t sx = cx + (int16_t)(42 * sinf(sa));
        int16_t sy = cy - (int16_t)(42 * cosf(sa));
        int16_t tx = cx - (int16_t)(9 * sinf(sa));
        int16_t ty = cy + (int16_t)(9 * cosf(sa));
        spr.drawLine(tx, ty, sx, sy, T.accent);

        // Center Cap Jewel
        spr.fillCircle(cx, cy, 3, T.accent);
        spr.drawCircle(cx, cy, 3, T.primary);

        // Date Box at 3 o'clock
        spr.fillRoundRect(cx + 16, cy - 5, 18, 11, 2, T.bg);
        spr.drawRoundRect(cx + 16, cy - 5, 18, 11, 2, T.dim);
        char dBox[8]; snprintf(dBox, sizeof(dBox), "%02d", ti.tm_mday);
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString(dBox, cx + 19, cy - 3);

        // Bottom Date text
        char date[16]; snprintf(date, sizeof(date), "%02d / %02d", ti.tm_mday, ti.tm_mon + 1);
        spr.setTextColor(T.dim);
        spr.drawString(date, (TFT_W - strlen(date) * 6) / 2, 137);

    } else if (_face == 2) {
        // ── Face 2: Aviator Pilot / Military Cockpit Dial (Smooth Sweep) ──────
        const int16_t cx = TFT_W / 2, cy = 82, r = 48;

        spr.fillCircle(cx, cy, r, T.surface);
        spr.drawCircle(cx, cy, r, T.dim);

        // Aviator Numbers 12, 3, 6, 9
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString("12", cx - 6, cy - r + 4);
        spr.drawString("3",  cx + r - 10, cy - 3);
        spr.drawString("6",  cx - 3, cy + r - 11);
        spr.drawString("9",  cx - r + 4, cy - 3);

        // Minute Ticks
        for (int i = 0; i < 60; i += 5) {
            if (i % 15 == 0) continue;
            float a = i * (6.2831853f / 60.0f);
            int16_t x1 = cx + (int16_t)((r - 4) * sinf(a));
            int16_t y1 = cy - (int16_t)((r - 4) * cosf(a));
            int16_t x2 = cx + (int16_t)(r * sinf(a));
            int16_t y2 = cy - (int16_t)(r * cosf(a));
            spr.drawLine(x1, y1, x2, y2, T.dim);
        }

        // Luminous Pilot Sword Hands
        float ha = smoothHour * (6.2831853f / 12.0f);
        int16_t hx = cx + (int16_t)(25 * sinf(ha));
        int16_t hy = cy - (int16_t)(25 * cosf(ha));
        spr.drawLine(cx, cy, hx, hy, T.secondary);
        spr.drawLine(cx + 1, cy, hx + 1, hy, T.secondary);

        float ma = smoothMin * (6.2831853f / 60.0f);
        int16_t mx = cx + (int16_t)(38 * sinf(ma));
        int16_t my = cy - (int16_t)(38 * cosf(ma));
        spr.drawLine(cx, cy, mx, my, T.primary);
        spr.drawLine(cx + 1, cy, mx + 1, my, T.primary);

        // Smooth Aviation Orange Second Needle
        float sa = smoothSec * (6.2831853f / 60.0f);
        int16_t sx = cx + (int16_t)(43 * sinf(sa));
        int16_t sy = cy - (int16_t)(43 * cosf(sa));
        int16_t tx = cx - (int16_t)(10 * sinf(sa));
        int16_t ty = cy + (int16_t)(10 * cosf(sa));
        spr.drawLine(tx, ty, sx, sy, T.accent);

        spr.fillCircle(cx, cy, 3, T.accent);

        // Header UTC offset pill
        char utcBuf[16]; snprintf(utcBuf, sizeof(utcBuf), "UTC+%d:%02d", g_cfg.tzOffsetH, g_cfg.tzOffsetM);
        spr.setTextColor(T.dim);
        spr.drawString(utcBuf, (TFT_W - strlen(utcBuf) * 6) / 2, 137);

    } else if (_face == 3) {
        // ── Face 3: Minimalist Radial Orbit (Concentric Arcs) ────────────────
        const int16_t cx = TFT_W / 2, cy = 80;

        // Draw Orbit Tracks
        spr.drawCircle(cx, cy, 48, T.dim);
        spr.drawCircle(cx, cy, 36, T.dim);
        spr.drawCircle(cx, cy, 24, T.dim);

        // Smooth Second Orbital Dot on Outer Track (r=48)
        float sa = smoothSec * (6.2831853f / 60.0f);
        int16_t sx = cx + (int16_t)(48 * sinf(sa));
        int16_t sy = cy - (int16_t)(48 * cosf(sa));
        spr.fillCircle(sx, sy, 4, T.accent);

        // Minute Orbital Dot on Middle Track (r=36)
        float ma = smoothMin * (6.2831853f / 60.0f);
        int16_t mx = cx + (int16_t)(36 * sinf(ma));
        int16_t my = cy - (int16_t)(36 * cosf(ma));
        spr.fillCircle(mx, my, 5, T.secondary);

        // Hour Orbital Dot on Inner Track (r=24)
        float ha = smoothHour * (6.2831853f / 12.0f);
        int16_t hx = cx + (int16_t)(24 * sinf(ha));
        int16_t hy = cy - (int16_t)(24 * cosf(ha));
        spr.fillCircle(hx, hy, 5, T.primary);

        // Center Digital Readout
        char tBuf[10]; snprintf(tBuf, sizeof(tBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString(tBuf, cx - strlen(tBuf) * 3, cy - 3);

        // Bottom Date Strip
        char dBuf[24];
        const char* days[] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
        snprintf(dBuf, sizeof(dBuf), "%s  %02d/%02d", days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1);
        spr.setTextColor(T.dim);
        spr.drawString(dBuf, (TFT_W - strlen(dBuf) * 6) / 2, 137);

    } else if (_face == 4) {
        // ── Face 4: Retro Terminal LCD / Unix Console ─────────────────────────
        spr.fillRoundRect(4, 22, TFT_W - 8, 122, 4, T.surface);
        spr.drawRoundRect(4, 22, TFT_W - 8, 122, 4, T.secondary);

        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString(">> SYSTEM CLOCK v2.4", 10, 28);

        char buf[16];
        snprintf(buf, sizeof(buf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.primary);
        spr.drawString(buf, 12, 42);

        spr.setTextSize(1);
        spr.setTextColor(T.text);
        char dateBuf[28];
        snprintf(dateBuf, sizeof(dateBuf), "> DATE: %04d-%02d-%02d", ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday);
        spr.drawString(dateBuf, 10, 64);

        char doy[24];
        snprintf(doy, sizeof(doy), "> DOY:  #%03d / 365", ti.tm_yday + 1);
        spr.setTextColor(T.secondary);
        spr.drawString(doy, 10, 78);

        char up[24];
        uint32_t secUp = millis() / 1000;
        snprintf(up, sizeof(up), "> UP:   %uh %um", (unsigned)(secUp / 3600), (unsigned)((secUp % 3600) / 60));
        spr.setTextColor(T.text);
        spr.drawString(up, 10, 92);

        char sensLine[32];
        snprintf(sensLine, sizeof(sensLine), "> SENS: %.1f%s  %.0f%%", tempVal, tempUnitStr, g_sensor.humidity);
        spr.setTextColor(T.accent);
        spr.drawString(sensLine, 10, 106);

        char heap[24];
        snprintf(heap, sizeof(heap), "> HEAP: %u kB [OK]", (unsigned)(ESP.getFreeHeap() / 1024));
        spr.setTextColor(T.dim);
        spr.drawString(heap, 10, 120);

    } else if (_face == 5) {
        // ── Face 5: Smart Sensor Dashboard Face ──────────────────────────────
        // Top Clock Card
        DisplayManager::drawCard(4, 22, TFT_W - 8, 38, nullptr);
        char timeBuf[12];
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.primary);
        spr.drawString(timeBuf, (TFT_W - strlen(timeBuf) * 12) / 2, 27);

        char dateBuf[20];
        const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        snprintf(dateBuf, sizeof(dateBuf), "%s %02d/%02d", days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1);
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 45);

        // Middle Dual Sensors Cards
        int16_t cardW = (TFT_W - 12) / 2;
        DisplayManager::drawCard(4, 64, cardW, 40, "Temp");
        char tstr[12]; snprintf(tstr, sizeof(tstr), "%.1f %s", tempVal, tempUnitStr);
        spr.setTextColor(T.primary);
        spr.drawString(tstr, 8, 76);
        DisplayManager::drawProgressBar(8, 88, cardW - 8, 5, constrain(g_sensor.temperature / 45.0f, 0.0f, 1.0f), T.primary);

        DisplayManager::drawCard(8 + cardW, 64, cardW, 40, "Humidity");
        char hstr[12]; snprintf(hstr, sizeof(hstr), "%.0f%%", g_sensor.humidity);
        spr.setTextColor(T.secondary);
        spr.drawString(hstr, 12 + cardW, 76);
        DisplayManager::drawProgressBar(12 + cardW, 88, cardW - 8, 5, constrain(g_sensor.humidity / 100.0f, 0.0f, 1.0f), T.secondary);

        // Bottom Forecast Card
        DisplayManager::drawCard(4, 108, TFT_W - 8, 34, "Forecast");
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        DisplayManager::drawScrollingText(fc, 8, 122, TFT_W - 16, T.accent, 1);

    } else if (_face == 6) {
        // ── Face 6: Binary Matrix Cyber Clock ────────────────────────────────
        DisplayManager::drawCard(4, 22, TFT_W - 8, 62, "Binary Matrix");

        auto drawBinaryRow = [&](uint8_t val, uint8_t bits, int16_t y, uint16_t col) {
            int16_t startX = TFT_W - 18 - bits * 14;
            for (int8_t b = bits - 1; b >= 0; b--) {
                bool on = (val >> b) & 1;
                int16_t bx = startX + (bits - 1 - b) * 14;
                if (on) spr.fillCircle(bx, y, 4, col);
                else    spr.drawCircle(bx, y, 4, T.dim);
            }
        };

        spr.setTextSize(1);
        spr.setTextColor(T.primary);   spr.drawString("H", 12, 33);
        drawBinaryRow(ti.tm_hour, 5, 36, T.primary);

        spr.setTextColor(T.secondary); spr.drawString("M", 12, 47);
        drawBinaryRow(ti.tm_min,  6, 50, T.secondary);

        spr.setTextColor(T.accent);    spr.drawString("S", 12, 61);
        drawBinaryRow(ti.tm_sec,  6, 64, T.accent);

        // Digital Time Below
        char timeBuf[12];
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.primary);
        spr.drawString(timeBuf, (TFT_W - strlen(timeBuf) * 12) / 2, 92);

        char sub[28];
        snprintf(sub, sizeof(sub), "WiFi: %d dBm | %s", (int)WiFi.RSSI(), WiFi.localIP().toString().c_str());
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        DisplayManager::drawScrollingText(sub, 6, 120, TFT_W - 12, T.secondary, 1);

    } else if (_face == 7) {
        // ── Face 7: Typographic Word Clock ───────────────────────────────────
        spr.fillRoundRect(4, 22, TFT_W - 8, 120, 4, T.surface);
        spr.drawRoundRect(4, 22, TFT_W - 8, 120, 4, T.primary);

        // Determine active words based on current time
        uint8_t m = ti.tm_min;
        uint8_t h = (ti.tm_hour % 12 == 0) ? 12 : (ti.tm_hour % 12);
        if (m > 30) h = (h % 12) + 1; // E.g. "TEN TO FIVE"

        auto drawWord = [&](const char* word, int16_t x, int16_t y, bool active) {
            spr.setTextColor(active ? T.primary : T.dim);
            spr.drawString(word, x, y);
        };

        spr.setTextSize(1);
        drawWord("IT", 12, 28, true);
        drawWord("IS", 32, 28, true);
        drawWord("HALF", 56, 28, (m >= 25 && m < 35));
        drawWord("TEN", 92, 28, ((m >= 8 && m < 13) || (m >= 48 && m < 53)));

        drawWord("QUARTER", 12, 42, ((m >= 13 && m < 18) || (m >= 43 && m < 48)));
        drawWord("TWENTY", 68, 42, ((m >= 18 && m < 25) || (m >= 35 && m < 43)));

        drawWord("FIVE", 12, 56, ((m >= 3 && m < 8) || (m >= 23 && m < 28) || (m >= 33 && m < 38) || (m >= 53 && m < 58)));
        drawWord("MINUTES", 46, 56, (m % 5 != 0 && m != 0));
        drawWord("PAST", 12, 70, (m >= 3 && m <= 30));
        drawWord("TO", 50, 70, (m > 30 && m <= 57));

        const char* hNames[] = { "", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "TEN", "ELEVEN", "TWELVE" };
        char hLine[24]; snprintf(hLine, sizeof(hLine), "%s O'CLOCK", hNames[h]);
        spr.setTextColor(T.accent);
        spr.drawString(hLine, (TFT_W - strlen(hLine) * 6) / 2, 86);

        spr.drawFastHLine(8, 102, TFT_W - 16, T.dim);

        // Digital confirmation at bottom
        char digi[16]; snprintf(digi, sizeof(digi), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextColor(T.secondary);
        spr.drawString(digi, (TFT_W - strlen(digi) * 6) / 2, 110);

        char dStr[20]; snprintf(dStr, sizeof(dStr), "%02d/%02d/%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        spr.setTextColor(T.dim);
        spr.drawString(dStr, (TFT_W - strlen(dStr) * 6) / 2, 124);

    } else if (_face == 8) {
        // ── Face 8: Retro F-91 LCD Chrono (Square Vintage Bezel) ─────────────
        // Outer Resin Beveled Case Frame
        spr.fillRoundRect(4, 20, TFT_W - 8, 126, 6, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 126, 6, T.dim);
        spr.drawRoundRect(5, 21, TFT_W - 10, 124, 5, T.primary);

        // Corner screw accents
        spr.fillCircle(8, 24, 1, T.dim);
        spr.fillCircle(TFT_W - 8, 24, 1, T.dim);
        spr.fillCircle(8, 142, 1, T.dim);
        spr.fillCircle(TFT_W - 8, 142, 1, T.dim);

        // Top Case Markings
        spr.setTextSize(1);
        spr.setTextColor(T.secondary);
        spr.drawString("WATER 50M RESIST", (TFT_W - 16 * 6) / 2, 25);

        // Inner LCD Glass Window
        spr.fillRect(10, 36, TFT_W - 20, 78, T.bg);
        spr.drawRect(10, 36, TFT_W - 20, 78, T.dim);
        spr.drawRect(11, 37, TFT_W - 22, 76, T.surface);

        // Day of Week Matrix: [SU] [MO] [TU] [WE] [TH] [FR] [SA]
        const char* dowNames[] = {"SU","MO","TU","WE","TH","FR","SA"};
        for (uint8_t d = 0; d < 7; d++) {
            int16_t dx = 14 + d * 14;
            if (d == ti.tm_wday) {
                spr.fillRect(dx - 1, 40, 13, 9, T.primary);
                spr.setTextColor(T.bg);
            } else {
                spr.setTextColor(T.dim);
            }
            spr.drawString(dowNames[d], dx, 41);
        }

        // Date Box in Top-Right
        char dateBox[10];
        snprintf(dateBox, sizeof(dateBox), "%d-%02d", ti.tm_mon + 1, ti.tm_mday);
        spr.setTextColor(T.primary);
        spr.drawString(dateBox, TFT_W - 16 - strlen(dateBox) * 6, 52);

        // Indicator Pills: [24H] [ALM] [SIG]
        spr.setTextColor(T.accent);
        if (g_cfg.clock12h) {
            spr.drawString(ti.tm_hour >= 12 ? "PM" : "AM", 14, 52);
        } else {
            spr.drawString("24H", 14, 52);
        }
        spr.setTextColor(T.dim);
        spr.drawString("ALM", 38, 52);
        spr.drawString("SIG", 62, 52);

        // Big Retro LCD 7-Segment Main Digits
        char hrMin[8];
        if (g_cfg.clock12h) {
            uint8_t h12 = (ti.tm_hour % 12 == 0) ? 12 : (ti.tm_hour % 12);
            snprintf(hrMin, sizeof(hrMin), "%2d:%02d", h12, ti.tm_min);
        } else {
            snprintf(hrMin, sizeof(hrMin), "%02d:%02d", ti.tm_hour, ti.tm_min);
        }
        spr.setTextSize(3);
        spr.setTextColor(T.text);
        spr.drawString(hrMin, 14, 66);

        // Smaller Seconds Box
        char secStr[6];
        snprintf(secStr, sizeof(secStr), "%02d", ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString(secStr, 96, 73);

        // Sub-second Animated LCD Running Bar
        spr.setTextSize(1);
        int16_t barW = (int16_t)(smoothSec * ((TFT_W - 28.0f) / 60.0f));
        spr.drawFastHLine(14, 94, TFT_W - 28, T.dim);
        spr.fillRect(14, 93, barW, 3, T.accent);

        // Sensor / Battery Readout at LCD Bottom
        char batSens[28];
        snprintf(batSens, sizeof(batSens), "%.1f%s  |  %.0f%%RH", tempVal, tempUnitStr, g_sensor.humidity);
        spr.setTextColor(T.dim);
        spr.drawString(batSens, (TFT_W - strlen(batSens) * 6) / 2, 101);

        // Bottom Case Badges
        spr.drawFastHLine(16, 120, TFT_W - 32, T.dim);
        spr.setTextColor(T.primary);
        spr.drawString("ALARM CHRONOGRAPH", (TFT_W - 17 * 6) / 2, 124);
        spr.setTextColor(T.accent);
        spr.drawString("ILLUMINATOR", (TFT_W - 11 * 6) / 2, 135);

    } else if (_face == 9) {
        // ── Face 9: World Time Royale Multi-Display AE-1200 ──────────────────
        // Case Bezel
        spr.fillRoundRect(4, 20, TFT_W - 8, 126, 4, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 126, 4, T.dim);

        // Sub-Dial 1 (Top-Left): Analog Radar Clock
        const int16_t ax = 26, ay = 42, ar = 18;
        spr.fillCircle(ax, ay, ar, T.bg);
        spr.drawCircle(ax, ay, ar, T.primary);
        for (int i = 0; i < 12; i++) {
            float a = i * (6.2831853f / 12.0f);
            int16_t p1 = (i % 3 == 0) ? ar - 3 : ar - 2;
            spr.drawLine(ax + (int16_t)(p1 * sinf(a)), ay - (int16_t)(p1 * cosf(a)),
                         ax + (int16_t)(ar * sinf(a)), ay - (int16_t)(ar * cosf(a)), T.dim);
        }
        // Mini hour & min hands
        float ha = smoothHour * (6.2831853f / 12.0f);
        spr.drawLine(ax, ay, ax + (int16_t)(9 * sinf(ha)), ay - (int16_t)(9 * cosf(ha)), T.secondary);
        float ma = smoothMin * (6.2831853f / 60.0f);
        spr.drawLine(ax, ay, ax + (int16_t)(14 * sinf(ma)), ay - (int16_t)(14 * cosf(ma)), T.text);
        spr.fillCircle(ax, ay, 2, T.primary);

        // Sub-Dial 2 (Top-Right): World Map LCD Wireframe
        spr.fillRoundRect(50, 24, TFT_W - 56, 36, 3, T.bg);
        spr.drawRoundRect(50, 24, TFT_W - 56, 36, 3, T.dim);
        // Stylized World map continents
        spr.fillRect(56, 30, 14, 8, T.surface);
        spr.fillRect(72, 28, 18, 10, T.surface);
        spr.fillRect(94, 32, 16, 12, T.surface);
        spr.fillRect(60, 42, 10, 12, T.surface);
        spr.fillRect(80, 44, 12, 10, T.surface);
        // Pulsing home timezone dot
        spr.fillCircle(78, 34, 2, T.accent);
        spr.drawCircle(78, 34, 4, T.primary);
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString("WORLD TIME", 54, 26);

        // Middle Banner: Day of Week & Date
        spr.fillRoundRect(6, 64, TFT_W - 12, 20, 2, T.bg);
        spr.drawRoundRect(6, 64, TFT_W - 12, 20, 2, T.dim);

        const char* daysFull[] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
        char banner[28];
        snprintf(banner, sizeof(banner), "%s  %02d-%02d-%04d", daysFull[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString(banner, (TFT_W - strlen(banner) * 6) / 2, 70);

        // Main Digital Display Window
        spr.fillRoundRect(6, 88, TFT_W - 12, 36, 3, T.bg);
        spr.drawRoundRect(6, 88, TFT_W - 12, 36, 3, T.primary);

        char timeStr[12];
        snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(3);
        spr.setTextColor(T.text);
        spr.drawString(timeStr, (TFT_W - strlen(timeStr) * 18) / 2, 95);

        // Bottom Telemetry Bar
        char botSens[32];
        snprintf(botSens, sizeof(botSens), "%.1f%s  %.0fhPa  %.0f%%", tempVal, tempUnitStr, g_sensor.pressure, g_sensor.humidity);
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString(botSens, (TFT_W - strlen(botSens) * 6) / 2, 130);

    } else if (_face == 10) {
        // ── Face 10: Square 5600 Tactical Shock ──────────────────────────────
        // Thick Rugged Shock-Resist Case
        spr.fillRoundRect(4, 20, TFT_W - 8, 126, 6, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 126, 6, T.primary);
        spr.drawRoundRect(6, 22, TFT_W - 12, 122, 4, T.secondary);

        // Corner bumper blocks
        spr.fillRect(2, 34, 4, 14, T.primary);
        spr.fillRect(TFT_W - 6, 34, 4, 14, T.primary);
        spr.fillRect(2, 118, 4, 14, T.primary);
        spr.fillRect(TFT_W - 6, 118, 4, 14, T.primary);

        // Inscriptions
        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString("TOUGH SOLAR", 12, 24);
        spr.setTextColor(T.dim);
        spr.drawString("MULTI BAND 6", TFT_W - 12 - 12 * 6, 24);

        // Central Recessed LCD Display
        spr.fillRect(10, 36, TFT_W - 20, 84, T.bg);
        spr.drawRect(10, 36, TFT_W - 20, 84, T.dim);

        // Solar Battery Gauge: [E |||||| F]
        spr.setTextColor(T.dim);
        spr.drawString("PS", 14, 40);
        spr.drawString("SOLAR", 32, 40);
        spr.drawRect(66, 41, 46, 6, T.dim);
        spr.fillRect(68, 43, 40, 2, T.secondary);

        // Upper Section: Year-Month-Day + Day of Week
        char ymd[16];
        snprintf(ymd, sizeof(ymd), "%04d.%d-%d", ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday);
        spr.setTextColor(T.primary);
        spr.drawString(ymd, 14, 52);

        const char* dowTough[] = {"[SU]","[MO]","[TU]","[WE]","[TH]","[FR]","[SA]"};
        spr.setTextColor(T.accent);
        spr.drawString(dowTough[ti.tm_wday], TFT_W - 16 - strlen(dowTough[ti.tm_wday]) * 6, 52);

        // Big Tactical Time Readout
        char tTough[8];
        snprintf(tTough, sizeof(tTough), "%02d:%02d", ti.tm_hour, ti.tm_min);
        spr.setTextSize(3);
        spr.setTextColor(T.text);
        spr.drawString(tTough, 14, 66);

        char sTough[6];
        snprintf(sTough, sizeof(sTough), "%02d", ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString(sTough, 96, 74);

        // Tactical Telemetry & Zambretti Status
        spr.setTextSize(1);
        spr.drawFastHLine(14, 96, TFT_W - 28, T.dim);
        const char* zfc = SensorManager::getForecastLabel(g_sensor.zambretti);
        spr.setTextColor(T.accent);
        spr.drawString(zfc, 14, 102);

        // Bottom Protection Inscription
        spr.setTextColor(T.primary);
        spr.drawString("PROTECTION", (TFT_W - 10 * 6) / 2, 124);
        spr.setTextColor(T.secondary);
        spr.drawString("SHOCK RESIST 200M", (TFT_W - 17 * 6) / 2, 135);

    } else if (_face == 11) {
        // ── Face 11: Vintage Gold Databank ───────────────────────────────────
        spr.fillRoundRect(4, 20, TFT_W - 8, 126, 4, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 126, 4, T.primary);

        // Top Databank Mode Banner
        spr.fillRect(6, 22, TFT_W - 12, 12, T.bg);
        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString("DATABANK 50", 10, 24);
        char pgBuf[16]; snprintf(pgBuf, sizeof(pgBuf), "P:%02d/12", ti.tm_sec % 12 + 1);
        spr.setTextColor(T.dim);
        spr.drawString(pgBuf, TFT_W - 10 - strlen(pgBuf) * 6, 24);

        // Full Date Matrix
        char dMat[28];
        const char* mNames[] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        const char* dNames[] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
        snprintf(dMat, sizeof(dMat), "%s %02d %s %04d", dNames[ti.tm_wday], ti.tm_mday, mNames[ti.tm_mon], ti.tm_year + 1900);
        spr.setTextColor(T.primary);
        spr.drawString(dMat, (TFT_W - strlen(dMat) * 6) / 2, 38);

        // Main 7-Segment Time Display
        char timeStr[12];
        snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.text);
        spr.drawString(timeStr, (TFT_W - strlen(timeStr) * 12) / 2, 52);

        // 6-Cell Telemetry Data Matrix (3x2 grid)
        const int16_t gx = 6, gy = 74, gw = TFT_W - 12, gh = 66;
        spr.fillRect(gx, gy, gw, gh, T.bg);
        spr.drawRect(gx, gy, gw, gh, T.dim);
        spr.drawFastHLine(gx, gy + 22, gw, T.dim);
        spr.drawFastHLine(gx, gy + 44, gw, T.dim);
        spr.drawFastVLine(gx + gw / 2, gy, gh, T.dim);

        auto drawCell = [&](int col, int row, const char* label, const char* val, uint16_t colr) {
            int16_t cx = gx + col * (gw / 2) + 4;
            int16_t cy = gy + row * 22 + 2;
            spr.setTextSize(1);
            spr.setTextColor(T.dim);
            spr.drawString(label, cx, cy);
            spr.setTextColor(colr);
            spr.drawString(val, cx, cy + 10);
        };

        char c1[16]; snprintf(c1, sizeof(c1), "%.1f %s", tempVal, tempUnitStr);
        char c2[16]; snprintf(c2, sizeof(c2), "%.0f %%", g_sensor.humidity);
        char c3[16]; snprintf(c3, sizeof(c3), "%u kB", (unsigned)(ESP.getFreeHeap() / 1024));
        char c4[16]; snprintf(c4, sizeof(c4), "%d dBm", (int)WiFi.RSSI());
        char c5[16]; snprintf(c5, sizeof(c5), "%.0f hPa", g_sensor.pressure);
        char c6[16]; snprintf(c6, sizeof(c6), "%02uh%02um", (unsigned)(millis()/3600000), (unsigned)((millis()%3600000)/60000));

        drawCell(0, 0, "TEMP", c1, T.primary);
        drawCell(1, 0, "HUMID", c2, T.secondary);
        drawCell(0, 1, "HEAP", c3, T.accent);
        drawCell(1, 1, "WIFI", c4, T.text);
        drawCell(0, 2, "BARO", c5, T.primary);
        drawCell(1, 2, "UPTIME", c6, T.secondary);

    } else if (_face == 12) {
        // ── Face 12: Diver 200M Cushion Watch ────────────────────────────────
        const int16_t cx = TFT_W / 2, cy = 82;

        // Cushion Case Shape (Heavy rounded square case)
        spr.fillRoundRect(cx - 58, cy - 58, 116, 116, 16, T.surface);
        spr.drawRoundRect(cx - 58, cy - 58, 116, 116, 16, T.dim);
        spr.drawRoundRect(cx - 56, cy - 56, 112, 112, 14, T.primary);

        // Rotating Bezel Ring (r=48)
        spr.drawCircle(cx, cy, 48, T.secondary);
        spr.drawCircle(cx, cy, 47, T.dim);

        // 12 O'clock Inverted Triangle Luminous Pip
        spr.fillTriangle(cx - 5, cy - 44, cx + 5, cy - 44, cx, cy - 36, T.accent);
        spr.fillCircle(cx, cy - 40, 2, TFT_WHITE);

        // Bezel Numbers (10, 20, 30, 40, 50)
        spr.setTextSize(1);
        spr.setTextColor(T.secondary);
        spr.drawString("10", cx + 26, cy - 30);
        spr.drawString("20", cx + 34, cy + 8);
        spr.drawString("30", cx - 6,  cy + 37);
        spr.drawString("40", cx - 44, cy + 8);
        spr.drawString("50", cx - 36, cy - 30);

        // Dial Face (r=36)
        spr.fillCircle(cx, cy, 36, T.bg);
        spr.drawCircle(cx, cy, 36, T.dim);

        // Geometric Luminous Hour Markers
        for (int i = 0; i < 12; i++) {
            float a = i * (6.2831853f / 12.0f);
            int16_t mx = cx + (int16_t)(29 * sinf(a));
            int16_t my = cy - (int16_t)(29 * cosf(a));
            if (i == 0) {
                // Inverted triangle at 12
                spr.fillTriangle(mx - 4, my - 3, mx + 4, my - 3, mx, my + 3, T.accent);
            } else if (i == 6 || i == 9) {
                // Baton at 6 and 9
                spr.fillRect(mx - 2, my - 3, 5, 7, T.primary);
            } else if (i == 3) {
                // Date Window at 3 o'clock
                spr.fillRoundRect(mx - 4, my - 4, 14, 10, 2, T.surface);
                spr.drawRoundRect(mx - 4, my - 4, 14, 10, 2, T.dim);
                char dDay[4]; snprintf(dDay, sizeof(dDay), "%02d", ti.tm_mday);
                spr.setTextColor(T.primary);
                spr.drawString(dDay, mx - 2, my - 3);
            } else {
                // Round Phosphor Dots
                spr.fillCircle(mx, my, 2, T.primary);
            }
        }

        // Diver Inscription
        spr.setTextColor(T.accent);
        spr.drawString("DIVER 200m", cx - 28, cy + 12);

        // Broad Arrow Hour Hand
        float ha = smoothHour * (6.2831853f / 12.0f);
        int16_t hx = cx + (int16_t)(18 * sinf(ha));
        int16_t hy = cy - (int16_t)(18 * cosf(ha));
        spr.drawLine(cx, cy, hx, hy, T.secondary);
        spr.drawLine(cx + 1, cy, hx + 1, hy, T.secondary);
        spr.fillCircle(hx, hy, 3, T.secondary);

        // Sword Minute Hand
        float ma = smoothMin * (6.2831853f / 60.0f);
        int16_t mx = cx + (int16_t)(27 * sinf(ma));
        int16_t my = cy - (int16_t)(27 * cosf(ma));
        spr.drawLine(cx, cy, mx, my, T.text);
        spr.drawLine(cx + 1, cy, mx + 1, my, T.text);

        // Sweeping Second Needle with Luminous Lollipop
        float sa = smoothSec * (6.2831853f / 60.0f);
        int16_t sx = cx + (int16_t)(31 * sinf(sa));
        int16_t sy = cy - (int16_t)(31 * cosf(sa));
        int16_t tx = cx - (int16_t)(8 * sinf(sa));
        int16_t ty = cy + (int16_t)(8 * cosf(sa));
        spr.drawLine(tx, ty, sx, sy, T.accent);
        // Luminous lollipop
        int16_t lx = cx + (int16_t)(20 * sinf(sa));
        int16_t ly = cy - (int16_t)(20 * cosf(sa));
        spr.fillCircle(lx, ly, 3, T.accent);
        spr.drawCircle(lx, ly, 3, TFT_WHITE);

        spr.fillCircle(cx, cy, 2, TFT_WHITE);

        // Bottom Date Line
        char dLine[16]; snprintf(dLine, sizeof(dLine), "%02d / %02d", ti.tm_mday, ti.tm_mon + 1);
        spr.setTextColor(T.dim);
        spr.drawString(dLine, (TFT_W - strlen(dLine) * 6) / 2, 142);
    }

    // Page indicator dots at bottom (Centered & Scaled for 13 faces)
    for (uint8_t i = 0; i < FACE_COUNT; i++) {
        uint16_t c = (i == _face) ? T.primary : T.dim;
        spr.fillCircle(TFT_W / 2 - (FACE_COUNT * 6) / 2 + i * 6 + 3, TFT_H - 6, 1, c);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// AppWeather
// ══════════════════════════════════════════════════════════════════════════════
void AppWeather::onButtonLeft(bool isHold) {
    if (isHold) _theme = (_theme + 4) % 5;
    else        _theme = (_theme + 1) % 5;
    const char* themeNames[5] = { "Cyber Dashboard", "Sky Scene", "Analog Dials", "Retro Terminal", "Modern Minimal" };
    DisplayManager::showToast(themeNames[_theme % 5]);
}

void AppWeather::onButtonRight(bool isLong) {
    _theme = (_theme + 1) % 5;
    const char* themeNames[5] = { "Cyber Dashboard", "Sky Scene", "Analog Dials", "Retro Terminal", "Modern Minimal" };
    DisplayManager::showToast(themeNames[_theme % 5]);
}

void AppWeather::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (_theme == 0) {
        // ── Theme 0: Cyber Meteorology Dashboard ─────────────────────────────
        DisplayManager::drawHeader("Weather: Cyber");

        // Temperature (Big)
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%.1f", g_sensor.temperature);
        spr.setTextSize(3);
        spr.setTextColor(T.primary);
        spr.drawString(tbuf, 10, 24);

        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString("C", 10 + strlen(tbuf) * 18 + 2, 28);

        // Humidity Card
        DisplayManager::drawCard(4, 58, TFT_W - 8, 34, "Humidity");
        char hbuf[16];
        snprintf(hbuf, sizeof(hbuf), "%.0f%%", g_sensor.humidity);
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString(hbuf, 12, 74);
        DisplayManager::drawProgressBar(48, 74, TFT_W - 58, 8, g_sensor.humidity / 100.0f, T.secondary);

        // Pressure & Trend Card
        DisplayManager::drawCard(4, 96, TFT_W - 8, 34, "Barometer");
        char pbuf[32];
        const char* trendStr = (g_sensor.trend > 0) ? "Rising" : (g_sensor.trend < 0) ? "Falling" : "Steady";
        snprintf(pbuf, sizeof(pbuf), "%.0f hPa  %s", g_sensor.pressure, trendStr);
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString(pbuf, 12, 112);

        // Zambretti Forecast Badge
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        spr.fillRoundRect(4, 134, TFT_W - 8, 18, 3, T.surface);
        spr.drawRoundRect(4, 134, TFT_W - 8, 18, 3, T.primary);
        DisplayManager::drawScrollingText(fc, 8, 139, TFT_W - 16, T.primary, 1);

    } else if (_theme == 1) {
        // ── Theme 1: Animated Sky Scene ──────────────────────────────────────
        DisplayManager::drawHeader("Weather: Sky");

        // Top Sky Scene Canvas (y = 20 .. 76)
        spr.fillRoundRect(4, 20, TFT_W - 8, 56, 4, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 56, 4, T.dim);

        float anim = millis() * 0.002f;
        int16_t sunX = 32, sunY = 48;

        if (g_sensor.zambretti >= 15 || g_sensor.trend < 0) {
            // Rainy / Overcast Cloud with Falling Droplets
            spr.fillCircle(sunX - 6, sunY - 4, 10, T.dim);
            spr.fillCircle(sunX + 6, sunY - 6, 12, T.dim);
            spr.fillCircle(sunX + 16, sunY - 2, 9, T.dim);
            spr.fillRoundRect(sunX - 12, sunY, 32, 10, 4, T.dim);

            // Animated Rain streaks
            uint32_t t = millis() / 40;
            for (int i = 0; i < 4; i++) {
                int16_t rx = sunX - 8 + i * 8;
                int16_t ry = sunY + 8 + ((t + i * 6) % 14);
                spr.drawLine(rx, ry, rx - 2, ry + 4, T.secondary);
            }
        } else {
            // Rotating Sun with Solar Corona
            spr.fillCircle(sunX, sunY, 11, T.accent);
            spr.drawCircle(sunX, sunY, 12, T.primary);
            for (int i = 0; i < 8; i++) {
                float a = anim + i * (3.14159f / 4.0f);
                int16_t x1 = sunX + (int16_t)(14 * cosf(a));
                int16_t y1 = sunY + (int16_t)(14 * sinf(a));
                int16_t x2 = sunX + (int16_t)(18 * cosf(a));
                int16_t y2 = sunY + (int16_t)(18 * sinf(a));
                spr.drawLine(x1, y1, x2, y2, T.primary);
            }
        }

        // Big Temp & Status on the right
        char tbuf[16]; snprintf(tbuf, sizeof(tbuf), "%.1f C", g_sensor.temperature);
        spr.setTextSize(2);
        spr.setTextColor(T.primary);
        spr.drawString(tbuf, 66, 28);

        char hbuf[16]; snprintf(hbuf, sizeof(hbuf), "Hum: %.0f%%", g_sensor.humidity);
        spr.setTextSize(1);
        spr.setTextColor(T.secondary);
        spr.drawString(hbuf, 66, 48);

        char pbuf[20]; snprintf(pbuf, sizeof(pbuf), "%.0f hPa", g_sensor.pressure);
        spr.setTextColor(T.dim);
        spr.drawString(pbuf, 66, 60);

        // Bottom Forecast & Environmental Metrics Cards
        DisplayManager::drawCard(4, 80, TFT_W - 8, 30, "Condition");
        const char* cond = (g_sensor.zambretti <= 5) ? "SUNNY & CLEAR" :
                           (g_sensor.zambretti <= 12) ? "FAIR / PARTLY CLOUDY" :
                           (g_sensor.zambretti <= 18) ? "RAIN POSSIBLE" : "STORMY / RAIN";
        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString(cond, 10, 93);

        DisplayManager::drawCard(4, 114, TFT_W - 8, 32, "Forecast");
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        DisplayManager::drawScrollingText(fc, 8, 127, TFT_W - 16, T.primary, 1);

    } else if (_theme == 2) {
        // ── Theme 2: Analog Dual-Dial Climatron ──────────────────────────────
        DisplayManager::drawHeader("Weather: Dials");

        // Dial 1: Temperature (Left, cx=34, cy=66, r=26)
        int16_t c1X = 34, c1Y = 66, r = 26;
        spr.fillCircle(c1X, c1Y, r, T.surface);
        spr.drawCircle(c1X, c1Y, r, T.dim);
        spr.drawCircle(c1X, c1Y, r - 1, T.primary);

        // Temp Needle (-135 to +135 deg for 0 to 45 deg C)
        float tAngle = -2.356f + (constrain(g_sensor.temperature / 45.0f, 0.0f, 1.0f)) * 4.712f;
        int16_t tNx = c1X + (int16_t)((r - 5) * cosf(tAngle));
        int16_t tNy = c1Y + (int16_t)((r - 5) * sinf(tAngle));
        spr.drawLine(c1X, c1Y, tNx, tNy, T.primary);
        spr.fillCircle(c1X, c1Y, 3, T.accent);

        char tVal[12]; snprintf(tVal, sizeof(tVal), "%.1f C", g_sensor.temperature);
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString(tVal, c1X - strlen(tVal) * 3, c1Y + r + 3);

        // Dial 2: Humidity (Right, cx=94, cy=66, r=26)
        int16_t c2X = 94, c2Y = 66;
        spr.fillCircle(c2X, c2Y, r, T.surface);
        spr.drawCircle(c2X, c2Y, r, T.dim);
        spr.drawCircle(c2X, c2Y, r - 1, T.secondary);

        // Humid Needle (-135 to +135 deg for 0 to 100%)
        float hAngle = -2.356f + (constrain(g_sensor.humidity / 100.0f, 0.0f, 1.0f)) * 4.712f;
        int16_t hNx = c2X + (int16_t)((r - 5) * cosf(hAngle));
        int16_t hNy = c2Y + (int16_t)((r - 5) * sinf(hAngle));
        spr.drawLine(c2X, c2Y, hNx, hNy, T.secondary);
        spr.fillCircle(c2X, c2Y, 3, T.accent);

        char hVal[12]; snprintf(hVal, sizeof(hVal), "%.0f %%", g_sensor.humidity);
        spr.setTextColor(T.secondary);
        spr.drawString(hVal, c2X - strlen(hVal) * 3, c2Y + r + 3);

        // Labels above dials
        spr.setTextColor(T.dim);
        spr.drawString("TEMP", c1X - 12, 26);
        spr.drawString("HUMID", c2X - 15, 26);

        // Bottom Barometer Tube
        DisplayManager::drawCard(4, 108, TFT_W - 8, 36, "Barometer");
        char pbuf[32]; snprintf(pbuf, sizeof(pbuf), "%.1f hPa", g_sensor.pressure);
        spr.setTextColor(T.text);
        spr.drawString(pbuf, 10, 120);
        float pPct = constrain((g_sensor.pressure - 950.0f) / 100.0f, 0.0f, 1.0f);
        DisplayManager::drawProgressBar(64, 120, TFT_W - 74, 8, pPct, T.accent);

    } else if (_theme == 3) {
        // ── Theme 3: Retro Sci-Fi Weather Terminal (CRTSpec) ──────────────────
        DisplayManager::drawHeader("ENV-TERMINAL v2.4");

        const int16_t termX = 4, termY = 20, termW = TFT_W - 8, termH = 124;
        spr.fillRect(termX, termY, termW, termH, T.bg);
        spr.drawRect(termX, termY, termW, termH, T.primary);
        spr.drawRect(termX + 1, termY + 1, termW - 2, termH - 2, T.dim);

        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString(">> SYSTEM METRICS:", termX + 6, termY + 6);

        char line1[32]; snprintf(line1, sizeof(line1), "TEMP:  %.1f C", g_sensor.temperature);
        spr.setTextColor(T.text);
        spr.drawString(line1, termX + 6, termY + 20);

        char line2[32]; snprintf(line2, sizeof(line2), "HUMID: %.1f %%", g_sensor.humidity);
        spr.drawString(line2, termX + 6, termY + 34);

        char line3[32]; snprintf(line3, sizeof(line3), "PRESS: %.1f hPa", g_sensor.pressure);
        spr.drawString(line3, termX + 6, termY + 48);

        const char* trendStr = (g_sensor.trend > 0) ? "RISING (+)" : (g_sensor.trend < 0) ? "FALLING (-)" : "STEADY (=)";
        char line4[32]; snprintf(line4, sizeof(line4), "TREND: %s", trendStr);
        spr.setTextColor(T.secondary);
        spr.drawString(line4, termX + 6, termY + 62);

        spr.drawFastHLine(termX + 4, termY + 76, termW - 8, T.dim);

        spr.setTextColor(T.accent);
        spr.drawString("ZAMBRETTI ADVISORY:", termX + 6, termY + 82);
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        DisplayManager::drawScrollingText(fc, termX + 6, termY + 96, termW - 12, T.primary, 1);

        char stat[32]; snprintf(stat, sizeof(stat), "[DHT11:OK  BMP280:OK]");
        spr.setTextColor(T.dim);
        spr.drawString(stat, termX + 6, termY + 110);

    } else if (_theme == 4) {
        // ── Theme 4: Modern Minimalist Weather Card (Bauhaus) ─────────────────
        DisplayManager::drawHeader("Weather: Minimal");

        // Big Hero Temp
        char tbuf[16]; snprintf(tbuf, sizeof(tbuf), "%.1f", g_sensor.temperature);
        spr.setTextSize(4);
        spr.setTextColor(T.primary);
        int16_t tw = strlen(tbuf) * 24;
        spr.drawString(tbuf, (TFT_W - tw) / 2 - 8, 24);

        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString("C", (TFT_W + tw) / 2 - 4, 28);

        // 3 Modern Pill Cards Below (y = 66 .. 104)
        int16_t cardW = (TFT_W - 16) / 3;
        
        // Card 1: Humid
        spr.fillRoundRect(4, 68, cardW, 36, 3, T.surface);
        spr.drawRoundRect(4, 68, cardW, 36, 3, T.dim);
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString("HUM", 8, 73);
        char hVal[12]; snprintf(hVal, sizeof(hVal), "%.0f%%", g_sensor.humidity);
        spr.setTextColor(T.secondary);
        spr.drawString(hVal, 8, 88);

        // Card 2: Baro
        spr.fillRoundRect(6 + cardW, 68, cardW, 36, 3, T.surface);
        spr.drawRoundRect(6 + cardW, 68, cardW, 36, 3, T.dim);
        spr.setTextColor(T.dim);
        spr.drawString("BARO", 10 + cardW, 73);
        char pVal[12]; snprintf(pVal, sizeof(pVal), "%.0f", g_sensor.pressure);
        spr.setTextColor(T.primary);
        spr.drawString(pVal, 10 + cardW, 88);

        // Card 3: Trend
        spr.fillRoundRect(8 + cardW * 2, 68, cardW, 36, 3, T.surface);
        spr.drawRoundRect(8 + cardW * 2, 68, cardW, 36, 3, T.dim);
        spr.setTextColor(T.dim);
        spr.drawString("TREND", 12 + cardW * 2, 73);
        const char* tSym = (g_sensor.trend > 0) ? "^ RISE" : (g_sensor.trend < 0) ? "v FALL" : "= STBL";
        spr.setTextColor(T.accent);
        spr.drawString(tSym, 12 + cardW * 2, 88);

        // Bottom Forecast Strip
        DisplayManager::drawCard(4, 110, TFT_W - 8, 34, "Forecast");
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        DisplayManager::drawScrollingText(fc, 8, 124, TFT_W - 16, T.primary, 1);
    }

    // Page indicator dots at bottom (5 themes)
    for (uint8_t i = 0; i < 5; i++) {
        uint16_t c = (i == _theme) ? T.primary : T.dim;
        spr.fillCircle(TFT_W / 2 - (5 * 8) / 2 + i * 8 + 4, TFT_H - 8, 2, c);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// AppGraph
// ══════════════════════════════════════════════════════════════════════════════
void AppGraph::onEnter() {
    _sampleCount = SensorManager::readWeatherLog(_samples, WLOG_MAX_SAMPLES);
}

void AppGraph::onButtonLeft(bool isHold) {
    if (isHold) _mode = (Mode)((_mode - 1 + 4) % 4);
    else        _mode = (Mode)((_mode + 1) % 4);
}

void AppGraph::onButtonRight(bool isLong) {
    onEnter(); // Refresh from SPIFFS
    DisplayManager::showToast("Graph refreshed");
}

void AppGraph::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    const char* titles[] = { "Weather 48h", "Temp [°C]", "Humidity [%]", "Pressure [hPa]" };
    DisplayManager::drawHeader(titles[_mode]);

    if (_sampleCount < 2) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("Logging weather...", 16, 60);
        spr.drawString("Need >= 2 samples", 16, 76);
        spr.drawString("Log interval: 10m", 16, 92);
        return;
    }

    // Chart dimensions (Leave 24px on left for Y-axis labels and 16px at bottom for X-axis labels)
    const int16_t gx = 24, gy = 20, gw = TFT_W - 28, gh = 84;

    // Outer Plot Area
    spr.fillRect(gx, gy, gw, gh, T.surface);
    spr.drawRect(gx, gy, gw, gh, T.dim);

    // Horizontal & Vertical Grid Lines
    spr.drawFastHLine(gx + 1, gy + gh / 4,     gw - 2, T.bg);
    spr.drawFastHLine(gx + 1, gy + gh / 2,     gw - 2, T.bg);
    spr.drawFastHLine(gx + 1, gy + 3 * gh / 4, gw - 2, T.bg);

    spr.drawFastVLine(gx + gw / 4,     gy + 1, gh - 2, T.bg);
    spr.drawFastVLine(gx + gw / 2,     gy + 1, gh - 2, T.bg);
    spr.drawFastVLine(gx + 3 * gw / 4, gy + 1, gh - 2, T.bg);

    // Y-Axis Tick Marks on left border
    spr.drawFastHLine(gx - 3, gy,          3, T.text);
    spr.drawFastHLine(gx - 2, gy + gh / 2, 2, T.dim);
    spr.drawFastHLine(gx - 3, gy + gh - 1, 3, T.text);

    // X-Axis Tick Marks on bottom border
    spr.drawFastVLine(gx,              gy + gh, 3, T.text);
    spr.drawFastVLine(gx + gw / 2,     gy + gh, 2, T.dim);
    spr.drawFastVLine(gx + gw - 1,     gy + gh, 3, T.text);

    // Helper lambda to draw series and determine min/max
    float curMin = 0, curMax = 0, curLatest = 0;
    auto drawSeries = [&](float WeatherSample::*field, uint16_t color, bool computeLabels) {
        float minV = _samples[0].*field, maxV = _samples[0].*field;
        for (uint16_t i = 1; i < _sampleCount; i++) {
            float v = _samples[i].*field;
            if (v < minV) minV = v;
            if (v > maxV) maxV = v;
        }
        if (maxV - minV < 0.01f) maxV += 1.0f;

        if (computeLabels) {
            curMin = minV;
            curMax = maxV;
            curLatest = _samples[_sampleCount - 1].*field;
        }

        int16_t prevPx = -1, prevPy = -1;
        for (uint16_t i = 0; i < _sampleCount; i++) {
            float v = _samples[i].*field;
            int16_t px = gx + (int16_t)((float)i / (_sampleCount - 1) * (gw - 2)) + 1;
            int16_t py = gy + gh - 2 - (int16_t)((v - minV) / (maxV - minV) * (gh - 4));
            if (prevPx >= 0) {
                spr.drawLine(prevPx, prevPy, px, py, color);
                spr.drawLine(prevPx, prevPy + 1, px, py + 1, color);
            }
            prevPx = px; prevPy = py;
        }
    };

    if (_mode == ALL) {
        drawSeries(&WeatherSample::temp,     RGB565(255, 70,  70),  false);
        drawSeries(&WeatherSample::humidity, RGB565(70,  190, 255), false);
        drawSeries(&WeatherSample::pressure, RGB565(90,  240, 90),  false);

        // Y-Axis generic scale for ALL mode
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString("MAX", 2, gy - 2);
        spr.drawString("MID", 2, gy + gh / 2 - 3);
        spr.drawString("MIN", 2, gy + gh - 8);
    } else if (_mode == TEMP) {
        drawSeries(&WeatherSample::temp, RGB565(255, 70, 70), true);
        spr.setTextSize(1);
        spr.setTextColor(RGB565(255, 100, 100));
        char yMaxBuf[8], yMidBuf[8], yMinBuf[8];
        snprintf(yMaxBuf, sizeof(yMaxBuf), "%.0fC", curMax);
        snprintf(yMidBuf, sizeof(yMidBuf), "%.0fC", (curMax + curMin) * 0.5f);
        snprintf(yMinBuf, sizeof(yMinBuf), "%.0fC", curMin);
        spr.drawString(yMaxBuf, 2, gy - 2);
        spr.drawString(yMidBuf, 2, gy + gh / 2 - 3);
        spr.drawString(yMinBuf, 2, gy + gh - 8);
    } else if (_mode == HUMID) {
        drawSeries(&WeatherSample::humidity, RGB565(70, 190, 255), true);
        spr.setTextSize(1);
        spr.setTextColor(RGB565(100, 200, 255));
        char yMaxBuf[8], yMidBuf[8], yMinBuf[8];
        snprintf(yMaxBuf, sizeof(yMaxBuf), "%.0f%%", curMax);
        snprintf(yMidBuf, sizeof(yMidBuf), "%.0f%%", (curMax + curMin) * 0.5f);
        snprintf(yMinBuf, sizeof(yMinBuf), "%.0f%%", curMin);
        spr.drawString(yMaxBuf, 2, gy - 2);
        spr.drawString(yMidBuf, 2, gy + gh / 2 - 3);
        spr.drawString(yMinBuf, 2, gy + gh - 8);
    } else if (_mode == PRESS) {
        drawSeries(&WeatherSample::pressure, RGB565(90, 240, 90), true);
        spr.setTextSize(1);
        spr.setTextColor(RGB565(120, 250, 120));
        char yMaxBuf[8], yMidBuf[8], yMinBuf[8];
        snprintf(yMaxBuf, sizeof(yMaxBuf), "%.0f", curMax);
        snprintf(yMidBuf, sizeof(yMidBuf), "%.0f", (curMax + curMin) * 0.5f);
        snprintf(yMinBuf, sizeof(yMinBuf), "%.0f", curMin);
        spr.drawString(yMaxBuf, 0, gy - 2);
        spr.drawString(yMidBuf, 0, gy + gh / 2 - 3);
        spr.drawString(yMinBuf, 0, gy + gh - 8);
    }

    // ── X-Axis Time Domain Labels ────────────────────────────────────────────
    uint32_t totalMin = (_sampleCount - 1) * 10;
    char xOld[8], xMid[8];
    if (totalMin >= 60) {
        snprintf(xOld, sizeof(xOld), "-%dh", (int)(totalMin / 60));
        snprintf(xMid, sizeof(xMid), "-%dh", (int)(totalMin / 120));
    } else {
        snprintf(xOld, sizeof(xOld), "-%dm", (int)totalMin);
        snprintf(xMid, sizeof(xMid), "-%dm", (int)(totalMin / 2));
    }

    spr.setTextSize(1);
    spr.setTextColor(T.text);
    spr.drawString(xOld, gx, gy + gh + 4);
    spr.setTextColor(T.dim);
    spr.drawString(xMid, gx + gw / 2 - (strlen(xMid) * 3), gy + gh + 4);
    spr.setTextColor(T.primary);
    spr.drawString("NOW", gx + gw - 18, gy + gh + 4);

    // ── Legend & Current Stats Row (y = 118 .. 144) ──────────────────────────
    spr.drawFastHLine(4, 118, TFT_W - 8, T.surface);

    if (_mode == ALL) {
        spr.setTextSize(1);
        spr.setTextColor(RGB565(255, 70, 70));  spr.drawString("T:Red", 4, 124);
        spr.setTextColor(RGB565(70, 190, 255)); spr.drawString("H:Blu", 46, 124);
        spr.setTextColor(RGB565(90, 240, 90));  spr.drawString("P:Grn", 88, 124);

        char summary[32];
        snprintf(summary, sizeof(summary), "%.1fC  %.0f%%  %.0fhPa",
                 _samples[_sampleCount - 1].temp,
                 _samples[_sampleCount - 1].humidity,
                 _samples[_sampleCount - 1].pressure);
        spr.setTextColor(T.secondary);
        spr.drawString(summary, (TFT_W - strlen(summary) * 6) / 2, 136);
    } else {
        char statBuf[32];
        if (_mode == TEMP) {
            snprintf(statBuf, sizeof(statBuf), "Now: %.1fC  [Lo:%.1f Hi:%.1f]", curLatest, curMin, curMax);
        } else if (_mode == HUMID) {
            snprintf(statBuf, sizeof(statBuf), "Now: %.0f%%  [Lo:%.0f Hi:%.0f]", curLatest, curMin, curMax);
        } else if (_mode == PRESS) {
            snprintf(statBuf, sizeof(statBuf), "Now: %.0f [Lo:%.0f Hi:%.0f]", curLatest, curMin, curMax);
        }
        spr.setTextSize(1);
        spr.setTextColor(T.text);
        spr.drawString(statBuf, (TFT_W - strlen(statBuf) * 6) / 2, 126);

        spr.setTextColor(T.dim);
        char smpBuf[24];
        snprintf(smpBuf, sizeof(smpBuf), "Samples: %d / %d", _sampleCount, WLOG_MAX_SAMPLES);
        spr.drawString(smpBuf, (TFT_W - strlen(smpBuf) * 6) / 2, 137);
    }

    // ── Navigation Hint ──────────────────────────────────────────────────────
    spr.setTextColor(T.dim);
    spr.drawString("< mode  hold< prev  > reload", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppNetwork
// ══════════════════════════════════════════════════════════════════════════════
void AppNetwork::onButtonLeft(bool isHold) {
    if (isHold) _page = (_page + 2) % 3;
    else        _page = (_page + 1) % 3;
}

void AppNetwork::onButtonRight(bool isLong) {
    if (_page == 0) {
        char msg[48];
        snprintf(msg, sizeof(msg), "IP: %s", WiFi.localIP().toString().c_str());
        DisplayManager::showToast(msg, 3000);
    } else {
        _page = (_page + 1) % 3;
    }
}

void AppNetwork::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (_page == 0) {
        DisplayManager::drawHeader("WiFi & Web API");

        spr.setTextColor(WiFi.status() == WL_CONNECTED ? T.primary : T.accent);
        spr.setTextSize(1);
        spr.drawString(WiFi.status() == WL_CONNECTED ? "Status: Connected" : "Status: Offline", 6, 24);

        spr.setTextColor(T.text);
        char ssidStr[36];
        snprintf(ssidStr, sizeof(ssidStr), "SSID: %s", g_cfg.ssid[0] ? g_cfg.ssid : "NanoDeck-AP");
        spr.drawString(ssidStr, 6, 38);

        char ip[32];
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(ip, sizeof(ip), "IP: %s", WiFi.localIP().toString().c_str());
        } else {
            snprintf(ip, sizeof(ip), "IP: %s", WiFi.softAPIP().toString().c_str());
        }
        spr.drawString(ip, 6, 52);

        int32_t rssi = WiFi.RSSI();
        char rssiStr[24];
        snprintf(rssiStr, sizeof(rssiStr), "Signal: %d dBm", (int)rssi);
        spr.setTextColor(T.secondary);
        spr.drawString(rssiStr, 6, 66);
        float rssiPct = constrain((rssi + 100) / 50.0f, 0.0f, 1.0f);
        DisplayManager::drawProgressBar(6, 78, TFT_W - 12, 6, rssiPct, T.secondary);

        spr.drawFastHLine(6, 92, TFT_W - 12, T.dim);

        char gw[32];
        snprintf(gw, sizeof(gw), "Gateway: %s", WiFi.gatewayIP().toString().c_str());
        spr.setTextColor(T.text);
        spr.drawString(gw, 6, 100);

        char mac[32];
        snprintf(mac, sizeof(mac), "MAC: %s", WiFi.macAddress().c_str());
        spr.setTextColor(T.dim);
        spr.drawString(mac, 6, 116);

        spr.setTextColor(T.accent);
        spr.drawString("Web API: Port 80 [OK]", 6, 132);
    } else if (_page == 1) {
        DisplayManager::drawHeader("Web UI QR Code");
        
        char url[64];
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(url, sizeof(url), "http://%s", WiFi.localIP().toString().c_str());
        } else {
            snprintf(url, sizeof(url), "http://%s", WiFi.softAPIP().toString().c_str());
        }
        
        QRCode qrcode;
        uint8_t qrcodeData[qrcode_getBufferSize(3)];
        qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, url);

        int scale = 3;
        int offsetX = (TFT_W - (qrcode.size * scale)) / 2;
        int offsetY = 24;

        spr.fillRect(offsetX - 4, offsetY - 4, (qrcode.size * scale) + 8, (qrcode.size * scale) + 8, TFT_WHITE);
        
        for (uint8_t y = 0; y < qrcode.size; y++) {
            for (uint8_t x = 0; x < qrcode.size; x++) {
                if (qrcode_getModule(&qrcode, x, y)) {
                    spr.fillRect(offsetX + (x * scale), offsetY + (y * scale), scale, scale, TFT_BLACK);
                }
            }
        }
        
        spr.setTextColor(T.primary);
        spr.setTextSize(1);
        spr.drawString("Scan to Open", (TFT_W - 72) / 2, 120);
        spr.setTextColor(T.dim);
        spr.drawString(url, (TFT_W - strlen(url)*6) / 2, 134);
    } else if (_page == 2) {
        DisplayManager::drawHeader("GitHub Repo");
        
        const char* url = "https://github.com/the-chaos-genius/nanoDeck-esp32";
        
        QRCode qrcode;
        uint8_t qrcodeData[qrcode_getBufferSize(5)];
        qrcode_initText(&qrcode, qrcodeData, 5, ECC_LOW, url);

        int scale = 2;
        int offsetX = (TFT_W - (qrcode.size * scale)) / 2;
        int offsetY = 28;

        spr.fillRect(offsetX - 4, offsetY - 4, (qrcode.size * scale) + 8, (qrcode.size * scale) + 8, TFT_WHITE);
        
        for (uint8_t y = 0; y < qrcode.size; y++) {
            for (uint8_t x = 0; x < qrcode.size; x++) {
                if (qrcode_getModule(&qrcode, x, y)) {
                    spr.fillRect(offsetX + (x * scale), offsetY + (y * scale), scale, scale, TFT_BLACK);
                }
            }
        }
        
        spr.setTextColor(T.primary);
        spr.setTextSize(1);
        spr.drawString("Scan for Source", (TFT_W - 90) / 2, 114);
        spr.setTextColor(T.dim);
        spr.drawString("nanoDeck-esp32", (TFT_W - 14*6) / 2, 128);
    }

    // Page indicators
    for (uint8_t i = 0; i < 3; i++) {
        uint16_t c = (i == _page) ? T.primary : T.dim;
        spr.fillCircle(TFT_W / 2 - (3 * 8) / 2 + i * 8 + 4, TFT_H - 8, 2, c);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// AppSysstat
// ══════════════════════════════════════════════════════════════════════════════
void AppSysstat::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("ESP32 System");

    auto drawStat = [&](const char* lbl, float pct, uint16_t col, int16_t y, const char* extra) {
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString(lbl, 6, y);
        spr.setTextColor(col);
        spr.drawString(extra, TFT_W - strlen(extra) * 6 - 6, y);
        DisplayManager::drawProgressBar(6, y + 10, TFT_W - 12, 6, pct, col);
    };

    // 1. CPU Frequency
    char cpuVal[16];
    snprintf(cpuVal, sizeof(cpuVal), "%d MHz", (int)getCpuFrequencyMhz());
    drawStat("CPU", 1.0f, T.primary, 24, cpuVal);

    // 2. RAM (Heap)
    uint32_t freeHeap = ESP.getFreeHeap();
    uint32_t totalHeap = ESP.getHeapSize();
    float heapUsedPct = (totalHeap > 0) ? (float)(totalHeap - freeHeap) / (float)totalHeap : 0.0f;
    char ramVal[16];
    snprintf(ramVal, sizeof(ramVal), "%d kB", (int)(freeHeap / 1024));
    drawStat("Heap Free", 1.0f - heapUsedPct, T.secondary, 46, ramVal);

    // 3. SPIFFS Flash
    size_t totalBytes = SPIFFS.totalBytes();
    size_t usedBytes = SPIFFS.usedBytes();
    float fsUsedPct = (totalBytes > 0) ? (float)usedBytes / (float)totalBytes : 0.0f;
    char fsVal[16];
    snprintf(fsVal, sizeof(fsVal), "%d%%", (int)(fsUsedPct * 100));
    drawStat("Storage", fsUsedPct, T.accent, 68, fsVal);

    spr.drawFastHLine(6, 92, TFT_W - 12, T.dim);

    // 4. Bluetooth Remote & Tasks
    spr.setTextColor(T.secondary);
    spr.setTextSize(1);
    spr.drawString("BLE: NanoDeck Remote", 6, 100);
    spr.drawString("FreeRTOS: Dual Core", 6, 114);

    // 5. Uptime
    uint32_t sec = millis() / 1000;
    uint32_t min = sec / 60;
    uint32_t hr = min / 60;
    char up[32];
    snprintf(up, sizeof(up), "Uptime: %02d:%02d:%02d", (int)(hr % 24), (int)(min % 60), (int)(sec % 60));
    spr.setTextColor(T.dim);
    spr.drawString(up, 6, 132);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppSettings
// ══════════════════════════════════════════════════════════════════════════════
static const char* ALL_APP_NAMES[17] = {
    "Clock", "Weather", "Graph", "Network", "System",
    "Settings", "Pomodoro", "Tasks", "Alarm",
    "Media", "Visualizer", "Macros", "Quotes", "GPIO", "Reader",
    "Desk Pet", "Dino Run"
};

static const char* ICON_STYLE_NAMES[4] = {
    "Cyber Neon", "8-Bit Pixel", "Modern Flat", "Holo HUD"
};

static const char* OLED_MODE_NAMES[8] = {
    "App Hints", "Clock & Env", "System Stats", "Audio VU", "GPIO Pins", "Display OFF",
    "WiFi Status", "Pomodoro"
};

static const char* POMO_PRESET_NAMES[3] = { "25/5m", "50/10m", "15/3m" };

void AppSettings::onButtonLeft(bool isHold) {
    if (_mode == 0) {
        if (isHold) _sel = (_sel - 1 + 9) % 9;
        else        _sel = (_sel + 1) % 9;
    } else {
        // App Visibility Editor: 14 apps (0..13) + 1 Back button (14) = 15 items
        if (isHold) _appSel = (_appSel - 1 + 18) % 18;
        else        _appSel = (_appSel + 1) % 18;
    }
}

void AppSettings::onButtonRight(bool isLong) {
    if (_mode == 0) {
        if (_sel == 0) {
            // 0: Theme
            uint8_t next = ((uint8_t)g_cfg.theme + 1) % THEME_COUNT;
            g_cfg.theme = (ThemeId)next;
            g_activeTheme = g_cfg.theme;
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 1) {
            // 1: Brightness
            g_cfg.brightness = (g_cfg.brightness + 64 > 255) ? 64 : g_cfg.brightness + 64;
            DisplayManager::setBrightness(g_cfg.brightness);
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 2) {
            // 2: Icon Style
            uint8_t next = ((uint8_t)g_cfg.iconStyle + 1) % ICON_STYLE_COUNT;
            g_cfg.iconStyle = (IconStyle)next;
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 3) {
            // 3: OLED Mode
            uint8_t next = ((uint8_t)g_cfg.oledMode + 1) % OLED_MODE_COUNT;
            g_cfg.oledMode = (OledMode)next;
            StorageManager::saveConfig(g_cfg);
            DisplayManager::requestOledUpdate();
        } else if (_sel == 4) {
            // 4: Temperature Unit (°C / °F)
            g_cfg.tempUnitF = !g_cfg.tempUnitF;
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 5) {
            // 5: Auto-Dim Inactivity Timer (60s -> 120s -> 300s -> 0/OFF)
            if (g_cfg.autoDimSec == 60)       g_cfg.autoDimSec = 120;
            else if (g_cfg.autoDimSec == 120) g_cfg.autoDimSec = 300;
            else if (g_cfg.autoDimSec == 300) g_cfg.autoDimSec = 0;
            else                              g_cfg.autoDimSec = 60;
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 6) {
            // 6: Clock Format (24h / 12h)
            g_cfg.clock12h = !g_cfg.clock12h;
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 7) {
            // 7: Pomodoro Presets
            g_cfg.pomPreset = (g_cfg.pomPreset + 1) % 3;
            if (g_cfg.pomPreset == 0)      { g_cfg.pomWorkMin = 25; g_cfg.pomBreakMin = 5; }
            else if (g_cfg.pomPreset == 1) { g_cfg.pomWorkMin = 50; g_cfg.pomBreakMin = 10; }
            else                           { g_cfg.pomWorkMin = 15; g_cfg.pomBreakMin = 3; }
            StorageManager::saveConfig(g_cfg);
        } else if (_sel == 8) {
            // 8: Menu Apps Visibility Editor
            _mode = 1;
            _appSel = 0;
        }
    } else {
        // Mode 1: App Visibility Editor
        if (_appSel == 17 || isLong) {
            // Back / Save — item 14 is the Back button
            _mode = 0;
            StorageManager::saveConfig(g_cfg);
            return;
        }

        if (_appSel == 5) {
            // Settings app is locked ON so user is never locked out
            return;
        }

        // Toggle visibility bit
        g_cfg.appVisibleMask ^= (1 << _appSel);
        // Ensure Settings (bit 5) remains ON
        g_cfg.appVisibleMask |= (1 << 5);
        StorageManager::saveConfig(g_cfg);
    }
}

void AppSettings::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (_mode == 0) {
        DisplayManager::drawHeader("Settings");

        const char* labels[] = {
            "Theme", "Brightness", "Icon Style", "OLED Mode", "Temp Unit",
            "Auto-Dim", "Clock Time", "Pomodoro", "Menu Apps"
        };

        uint8_t start = (_sel > 2) ? _sel - 2 : 0;
        if (start > 4) start = 4;

        for (uint8_t i = start; i < start + 5 && i < 9; i++) {
            int16_t y = 20 + (i - start) * 24;
            bool sel = (i == (uint8_t)_sel);

            spr.fillRoundRect(4, y, TFT_W - 14, 22, 3, T.surface);
            if (sel) {
                spr.drawRoundRect(4, y, TFT_W - 14, 22, 3, T.primary);
                spr.drawRoundRect(5, y + 1, TFT_W - 16, 20, 2, T.secondary);
            } else {
                spr.drawRoundRect(4, y, TFT_W - 14, 22, 3, T.dim);
            }

            spr.setTextSize(1);
            spr.setTextColor(sel ? T.primary : T.text);
            char lbl[24];
            snprintf(lbl, sizeof(lbl), "%s%s", sel ? ">" : " ", labels[i]);
            spr.drawString(lbl, 8, y + 7);

            char val[24] = "";
            uint16_t valCol = T.secondary;
            if (i == 0) {
                strlcpy(val, THEMES[g_cfg.theme].name, sizeof(val));
                valCol = T.accent;
            } else if (i == 1) {
                snprintf(val, sizeof(val), "%d%%", (int)(g_cfg.brightness * 100 / 255));
                valCol = T.secondary;
            } else if (i == 2) {
                strlcpy(val, ICON_STYLE_NAMES[g_cfg.iconStyle], sizeof(val));
                valCol = T.primary;
            } else if (i == 3) {
                strlcpy(val, OLED_MODE_NAMES[g_cfg.oledMode % OLED_MODE_COUNT], sizeof(val));
                valCol = T.accent;
            } else if (i == 4) {
                strlcpy(val, g_cfg.tempUnitF ? "[°F]" : "[°C]", sizeof(val));
                valCol = T.secondary;
            } else if (i == 5) {
                if (g_cfg.autoDimSec == 0) strlcpy(val, "OFF", sizeof(val));
                else snprintf(val, sizeof(val), "%ds", (int)g_cfg.autoDimSec);
                valCol = T.text;
            } else if (i == 6) {
                strlcpy(val, g_cfg.clock12h ? "12h" : "24h", sizeof(val));
                valCol = T.secondary;
            } else if (i == 7) {
                strlcpy(val, POMO_PRESET_NAMES[g_cfg.pomPreset % 3], sizeof(val));
                valCol = T.accent;
            } else if (i == 8) {
                strlcpy(val, "[Edit]", sizeof(val));
                valCol = T.primary;
            }

            spr.setTextColor(valCol);
            spr.drawString(val, TFT_W - strlen(val) * 6 - 16, y + 7);
        }

        // Sleek Vertical Scrollbar on right edge
        spr.drawFastVLine(TFT_W - 5, 20, 118, T.dim);
        int16_t thumbY = 20 + (int16_t)(((float)_sel / 8.0f) * 96.0f);
        spr.fillRect(TFT_W - 6, thumbY, 3, 22, T.primary);

        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("< roll  > edit  BB:exit", 6, TFT_H - 10);

    } else {
        // Mode 1: Menu Apps Visibility Editor
        DisplayManager::drawHeader("Menu Apps (Hide/Show)");

        // Frame
        const int16_t padX = 4, padY = 20, padW = TFT_W - 8, padH = 124;
        spr.fillRect(padX, padY, padW, padH, T.surface);
        spr.drawRect(padX, padY, padW, padH, T.primary);
        spr.drawRect(padX + 1, padY + 1, padW - 2, padH - 2, T.dim);

        uint8_t start = (_appSel > 3) ? _appSel - 3 : 0;
        for (uint8_t i = start; i < 15 && i < start + 5; i++) {
            int16_t rowY = padY + 8 + (i - start) * 22;
            bool sel = (i == (uint8_t)_appSel);

            // Ruled line
            spr.drawFastHLine(padX + 4, rowY + 20, padW - 8, T.bg);

            if (sel) {
                spr.fillRect(padX + 2, rowY, padW - 4, 20, T.bg);
                spr.drawRect(padX + 2, rowY, padW - 4, 20, T.secondary);
            }

            if (i < 17) {
                bool isVis = (g_cfg.appVisibleMask & (1 << i)) != 0;
                uint16_t cbCol = isVis ? T.secondary : T.dim;
                spr.drawRect(padX + 6, rowY + 4, 11, 11, cbCol);
                if (isVis) {
                    spr.fillRect(padX + 8, rowY + 6, 7, 7, T.secondary);
                }

                spr.setTextSize(1);
                spr.setTextColor(sel ? T.primary : (isVis ? T.text : T.dim));
                char name[16];
                snprintf(name, sizeof(name), "%s%s", ALL_APP_NAMES[i], (i == 5) ? " (Lock)" : "");
                spr.drawString(name, padX + 22, rowY + 6);

                spr.setTextColor(isVis ? T.secondary : T.dim);
                spr.drawString(isVis ? "SHOW" : "HIDE", TFT_W - 38, rowY + 6);
            } else {
                // Item 17: Back / Save
                spr.setTextSize(1);
                spr.setTextColor(sel ? T.primary : T.accent);
                spr.drawString("< Back & Save", padX + 14, rowY + 6);
            }
        }

        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("< roll  > toggle  BB:exit", 6, TFT_H - 10);
    }
}
