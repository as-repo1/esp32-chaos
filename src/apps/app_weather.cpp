#include "app_weather.h"
#include "../display/tft_engine.h"
#include "../sensors/zambretti.h"
#include "../../include/config.h"

void AppWeather::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Weather");

    if (!g_sensor.valid) {
        tft.setTextColor(T.dim);
        tft.drawString("No sensor data", 10, 80);
        return;
    }

    // ── Temp (large) ──────────────────────────────────────────────────────────
    char buf[16];
    tft.setTextSize(3);
    tft.setTextColor(T.primary);
    snprintf(buf, sizeof buf, "%.1fC", g_sensor.temperature);
    tft.drawString(buf, 4, 24);

    // Trend arrow
    const char* trendSym = g_sensor.trend > 0 ? "^ Up" : (g_sensor.trend < 0 ? "v Dn" : "= St");
    uint16_t trendCol = g_sensor.trend > 0 ? T.secondary : (g_sensor.trend < 0 ? T.accent : T.dim);
    tft.setTextSize(1);
    tft.setTextColor(trendCol);
    tft.drawString(trendSym, TFT_W - 30, 30);

    // ── Humidity + Pressure row ────────────────────────────────────────────────
    tft.drawFastHLine(4, 58, TFT_W - 8, T.dim);
    tft.setTextSize(1);
    tft.setTextColor(T.secondary);
    snprintf(buf, sizeof buf, "Hum: %.0f%%", g_sensor.humidity);
    tft.drawString(buf, 4, 64);
    snprintf(buf, sizeof buf, "%.0fhPa", g_sensor.pressure);
    tft.drawString(buf, 4, 76);
    snprintf(buf, sizeof buf, "%.0fm ASL", g_sensor.altitude);
    tft.setTextColor(T.dim);
    tft.drawString(buf, 4, 88);

    // ── Forecast label ─────────────────────────────────────────────────────────
    tft.drawFastHLine(4, 102, TFT_W - 8, T.dim);
    tft.setTextColor(T.text);
    tft.setTextSize(1);
    const char* fc = Zambretti::forecastLabel(g_sensor.zambretti);
    // Word-wrap at 20 chars
    char fcBuf[40];
    strlcpy(fcBuf, fc, sizeof fcBuf);
    if (strlen(fcBuf) <= 21) {
        tft.drawString(fcBuf, 4, 108);
    } else {
        char line1[22], line2[22];
        strlcpy(line1, fcBuf, 22);
        strlcpy(line2, fcBuf + 21, 22);
        tft.drawString(line1, 4, 108);
        tft.drawString(line2, 4, 120);
    }

    // ── Humidity bar ──────────────────────────────────────────────────────────
    tft.setTextColor(T.dim);
    tft.drawString("Hum", TFT_W - 34, 64);
    TftEngine::drawProgressBar(TFT_W - 34, 74, 32, 6, g_sensor.humidity / 100.0f, T.secondary);
}
