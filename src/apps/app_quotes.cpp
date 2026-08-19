#include "app_quotes.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"

// Built-in quote bank (augmented by /quotes.json from SPIFFS if present)
static const char* QUOTES[] = {
    "Focus on\nprogress,\nnot perfection.",
    "Done is better\nthan perfect.",
    "Simplicity is\nthe ultimate\nsophistication.",
    "Build things\nthat matter.",
    "Ship it.",
    "One step at\na time.",
    "Stay curious.\nKeep building.",
    "The code is\nnot the product.\nThe value is.",
};
static const uint8_t QUOTE_COUNT = sizeof(QUOTES) / sizeof(QUOTES[0]);

void AppQuotes::onEnter() { _lastAuto = millis(); }

void AppQuotes::onButtonRight(bool l) {
    _idx = (_idx + 1) % QUOTE_COUNT;
    _lastAuto = millis();
}

void AppQuotes::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();

    // Auto-cycle every 30s
    if (millis() - _lastAuto > 30000) {
        _idx = (_idx + 1) % QUOTE_COUNT;
        _lastAuto = millis();
    }

    TftEngine::fillScreen();

    // Decorative border
    tft.drawRect(3, 3, TFT_W - 6, TFT_H - 6, T.dim);
    tft.drawRect(5, 5, TFT_W - 10, TFT_H - 10, T.surface);

    // Quote text — split on \n
    tft.setTextColor(T.primary);
    tft.setTextSize(2);
    const char* q = QUOTES[_idx];
    char line[24];
    int16_t y = 30;
    const char* p = q;
    while (*p) {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? nl - p : strlen(p);
        strlcpy(line, p, min(len + 1, (size_t)24));
        int16_t x = (TFT_W - strlen(line) * 12) / 2;
        tft.drawString(line, max((int16_t)8, x), y);
        y += 20;
        if (!nl) break;
        p = nl + 1;
    }

    // Quote index dots
    int16_t dotY = TFT_H - 16;
    for (uint8_t i = 0; i < QUOTE_COUNT; i++) {
        uint16_t col = (i == _idx) ? T.primary : T.dim;
        tft.fillCircle(TFT_W/2 - (QUOTE_COUNT * 6)/2 + i * 6 + 3, dotY, 2, col);
    }
}
