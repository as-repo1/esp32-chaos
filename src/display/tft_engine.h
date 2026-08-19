#pragma once
#include <TFT_eSPI.h>
#include "../../include/config.h"

namespace TftEngine {
    void      begin();
    TFT_eSPI& tft();
    void      setBrightness(uint8_t val);  // 0-255
    void      applyTheme(ThemeId id);

    // Drawing helpers (themed)
    void drawHeader(const char* title);
    void drawCard(int16_t x, int16_t y, int16_t w, int16_t h, const char* label = nullptr);
    void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float pct, uint16_t color = 0);
    void drawBarGraph(int16_t x, int16_t y, int16_t w, int16_t h,
                      const float* vals, uint8_t count, uint16_t color);
    void fillScreen();
}
