#include "app_graph.h"
#include "../display/tft_engine.h"
#include "../storage/weather_log.h"
#include <cmath>
#include "../../include/config.h"

static const uint16_t COL_TEMP  = RGB565(255, 80, 80);
static const uint16_t COL_HUMID = RGB565(80, 160, 255);
static const uint16_t COL_PRESS = RGB565(80, 220, 120);

void AppGraph::onEnter() {
    _sampleCount = WeatherLog::read(_samples, MAX_SAMPLES);
}

void AppGraph::onButtonRight(bool) {
    _mode = (_mode + 1) % 4;
}

static void drawLine(TFT_eSPI& tft, WeatherSample* s, uint16_t n, int16_t gx, int16_t gy, int16_t gw, int16_t gh,
                     float minV, float maxV, uint16_t col,
                     float WeatherSample::*field) {
    if (n < 2 || maxV <= minV) return;
    for (uint16_t i = 1; i < n; i++) {
        float v0 = s[i-1].*field;
        float v1 = s[i].*field;
        int16_t x0 = gx + (int16_t)((i-1) * (gw - 1) / (n - 1));
        int16_t x1 = gx + (int16_t)(i     * (gw - 1) / (n - 1));
        int16_t y0 = gy + gh - (int16_t)((v0 - minV) / (maxV - minV) * gh);
        int16_t y1 = gy + gh - (int16_t)((v1 - minV) / (maxV - minV) * gh);
        y0 = constrain(y0, gy, gy + gh);
        y1 = constrain(y1, gy, gy + gh);
        tft.drawLine(x0, y0, x1, y1, col);
    }
}

void AppGraph::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();

    const char* modeNames[] = {"All Metrics", "Temperature", "Humidity", "Pressure"};
    TftEngine::drawHeader(modeNames[_mode]);

    if (_sampleCount < 2) {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("Collecting data...", 4, 80);
        tft.drawString("(10 min intervals)", 4, 92);
        return;
    }

    // Graph area
    int16_t gx = 8, gy = 22, gw = TFT_W - 16, gh = TFT_H - 52;

    // Grid lines
    tft.drawRect(gx, gy, gw, gh, T.dim);
    for (int i = 1; i < 4; i++) {
        tft.drawFastHLine(gx, gy + gh * i / 4, gw, T.surface);
        tft.drawFastVLine(gx + gw * i / 4, gy, gh, T.surface);
    }

    if (_mode == 0 || _mode == 1) {
        float minT = _samples[0].temp, maxT = _samples[0].temp;
        for (uint16_t i = 1; i < _sampleCount; i++) { minT = min(minT, _samples[i].temp); maxT = max(maxT, _samples[i].temp); }
        drawLine(tft, _samples, _sampleCount, gx, gy, gw, gh, minT - 1, maxT + 1, COL_TEMP, &WeatherSample::temp);
    }
    if (_mode == 0 || _mode == 2) {
        float minH = _samples[0].humidity, maxH = _samples[0].humidity;
        for (uint16_t i = 1; i < _sampleCount; i++) { minH = min(minH, _samples[i].humidity); maxH = max(maxH, _samples[i].humidity); }
        drawLine(tft, _samples, _sampleCount, gx, gy, gw, gh, minH - 2, maxH + 2, COL_HUMID, &WeatherSample::humidity);
    }
    if (_mode == 0 || _mode == 3) {
        float minP = _samples[0].pressure, maxP = _samples[0].pressure;
        for (uint16_t i = 1; i < _sampleCount; i++) { minP = min(minP, _samples[i].pressure); maxP = max(maxP, _samples[i].pressure); }
        drawLine(tft, _samples, _sampleCount, gx, gy, gw, gh, minP - 2, maxP + 2, COL_PRESS, &WeatherSample::pressure);
    }

    // Legend
    int16_t ly = gy + gh + 4;
    tft.setTextSize(1);
    if (_mode == 0 || _mode == 1) { tft.setTextColor(COL_TEMP);  tft.drawString("T", gx, ly); }
    if (_mode == 0 || _mode == 2) { tft.setTextColor(COL_HUMID); tft.drawString("H", gx + 14, ly); }
    if (_mode == 0 || _mode == 3) { tft.setTextColor(COL_PRESS); tft.drawString("P", gx + 28, ly); }
    tft.setTextColor(T.dim);
    char buf[16];
    snprintf(buf, sizeof buf, "%u samples", _sampleCount);
    tft.drawString(buf, TFT_W - strlen(buf) * 6 - 4, ly);
}
