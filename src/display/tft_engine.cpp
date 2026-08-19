#include "tft_engine.h"
#include <Arduino.h>

static TFT_eSPI _tft;

namespace TftEngine {

void begin() {
    _tft.init();
    _tft.setRotation(2);  // 180° as per config
    _tft.fillScreen(theme().bg);
    _tft.setTextColor(theme().text, theme().bg);
    _tft.setTextSize(1);
}

TFT_eSPI& tft() { return _tft; }

void setBrightness(uint8_t val) {
    // If backlight is on a GPIO (BL connected to a pin) do analogWrite here.
    // Otherwise no-op (BL tied to 3.3V).
    // Uncomment and set BL_PIN in config.h if needed:
    // ledcWrite(0, val);
}

void applyTheme(ThemeId id) {
    _tft.fillScreen(THEMES[id].bg);
}

void drawHeader(const char* title) {
    const ThemePalette& T = theme();
    _tft.fillRect(0, 0, TFT_W, 18, T.surface);
    _tft.drawFastHLine(0, 18, TFT_W, T.primary);
    _tft.setTextColor(T.primary);
    _tft.setTextSize(1);
    _tft.drawString(title, 4, 4);
}

void drawCard(int16_t x, int16_t y, int16_t w, int16_t h, const char* label) {
    const ThemePalette& T = theme();
    _tft.fillRoundRect(x, y, w, h, 4, T.surface);
    _tft.drawRoundRect(x, y, w, h, 4, T.dim);
    if (label) {
        _tft.setTextColor(T.dim);
        _tft.setTextSize(1);
        _tft.drawString(label, x + 4, y + 4);
    }
}

void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float pct, uint16_t color) {
    const ThemePalette& T = theme();
    uint16_t c = color ? color : T.primary;
    _tft.fillRoundRect(x, y, w, h, 2, T.surface);
    _tft.drawRoundRect(x, y, w, h, 2, T.dim);
    int16_t fill = (int16_t)(pct * (w - 2));
    if (fill > 0) _tft.fillRect(x + 1, y + 1, fill, h - 2, c);
}

void drawBarGraph(int16_t x, int16_t y, int16_t w, int16_t h,
                  const float* vals, uint8_t count, uint16_t color) {
    if (count == 0) return;
    float maxV = 0;
    for (int i = 0; i < count; i++) if (vals[i] > maxV) maxV = vals[i];
    if (maxV < 0.001f) maxV = 1.0f;
    int16_t bw = w / count;
    for (int i = 0; i < count; i++) {
        int16_t bh = (int16_t)((vals[i] / maxV) * h);
        _tft.fillRect(x + i * bw + 1, y + h - bh, bw - 2, bh, color);
    }
}

void fillScreen() { _tft.fillScreen(theme().bg); }

} // namespace TftEngine
