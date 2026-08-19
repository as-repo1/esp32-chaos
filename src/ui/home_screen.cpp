#include "home_screen.h"

#include "../sensors/zambretti.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"
#include <time.h>
#include <WiFi.h>

namespace HomeScreen {

void init() {}

void render() {
    TFT_eSPI& tft = TftEngine::tft();
    const ThemePalette& T = theme();
    TftEngine::fillScreen();

    // ── Header bar ────────────────────────────────────────────────────────────
    tft.fillRect(0, 0, TFT_W, 14, T.surface);
    tft.drawFastHLine(0, 14, TFT_W, T.primary);
    tft.setTextColor(T.primary);
    tft.setTextSize(1);
    tft.drawString("NanoDeck", 2, 3);
    // WiFi icon right side
    tft.setTextColor(WiFi.status() == WL_CONNECTED ? T.secondary : T.dim);
    tft.drawString(WiFi.status() == WL_CONNECTED ? "WiFi" : "---", TFT_W - 26, 3);

    // ── Big digital clock ─────────────────────────────────────────────────────
    struct tm ti;
    if (getLocalTime(&ti)) {
        char timeBuf[9];
        snprintf(timeBuf, sizeof timeBuf, "%02d:%02d", ti.tm_hour, ti.tm_min);
        tft.setTextColor(T.primary);
        tft.setTextSize(3);
        int16_t tx = (TFT_W - 5 * 18) / 2;
        tft.drawString(timeBuf, tx, 20);

        char dateBuf[16];
        const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        snprintf(dateBuf, sizeof dateBuf, "%s %02d/%02d", days[ti.tm_wday], ti.tm_mday, ti.tm_mon+1);
        tft.setTextSize(1);
        tft.setTextColor(T.dim);
        tft.drawString(dateBuf, 28, 50);
    }

    // ── Weather mini-widget ───────────────────────────────────────────────────
    TftEngine::drawCard(2, 62, 62, 46, nullptr);
    if (g_sensor.valid) {
        char tmp[12];
        tft.setTextColor(T.primary);
        tft.setTextSize(2);
        snprintf(tmp, sizeof tmp, "%.0fC", g_sensor.temperature);
        tft.drawString(tmp, 6, 66);

        tft.setTextSize(1);
        tft.setTextColor(T.secondary);
        snprintf(tmp, sizeof tmp, "%.0f%%", g_sensor.humidity);
        tft.drawString(tmp, 6, 84);

        // Trend arrow
        tft.setTextColor(g_sensor.trend > 0 ? T.secondary : (g_sensor.trend < 0 ? T.accent : T.dim));
        tft.drawString(g_sensor.trend > 0 ? "^" : (g_sensor.trend < 0 ? "v" : "-"), 46, 66);
    } else {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("Sensor", 6, 72);
        tft.drawString("init...", 6, 84);
    }

    // ── Pomodoro mini-widget ──────────────────────────────────────────────────
    TftEngine::drawCard(66, 62, 60, 46, nullptr);
    tft.setTextColor(T.secondary);
    tft.setTextSize(1);
    tft.drawString("Pomodoro", 68, 64);
    // Placeholder: show "Idle" or actual countdown (app_pomodoro exposes a getter)
    tft.setTextColor(T.dim);
    tft.drawString("Idle", 80, 76);

    // ── Forecast label ────────────────────────────────────────────────────────
    if (g_sensor.valid) {
        TftEngine::drawCard(2, 112, TFT_W - 4, 18, nullptr);
        tft.setTextColor(T.text);
        tft.setTextSize(1);
        const char* fc = Zambretti::forecastLabel(g_sensor.zambretti);
        // Truncate to fit
        char fcBuf[22];
        strlcpy(fcBuf, fc, sizeof fcBuf);
        tft.drawString(fcBuf, 6, 117);
    }

    // ── Bottom hint ────────────────────────────────────────────────────────────
    tft.setTextColor(T.dim);
    tft.setTextSize(1);
    tft.drawString("hold> drawer  BB=QS", 2, TFT_H - 10);
}

void onButton(const ButtonEvent& ev) {
    // Home screen: left single/double just cycles nothing special
    // Could implement widget focus cycling here in future
}

} // namespace HomeScreen
