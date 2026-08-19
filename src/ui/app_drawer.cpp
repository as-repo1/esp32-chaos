#include "app_drawer.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"

static AppBase** _apps  = nullptr;
static uint8_t   _count = 0;
static int8_t    _sel   = 0;

// Grid: 3 columns x variable rows, 40x40 px each, starting at y=22
static const int16_t CELL_W = 42;
static const int16_t CELL_H = 44;
static const int16_t COLS   = 3;
static int16_t        _scrollY = 0;

namespace AppDrawer {

void init(AppBase** apps, uint8_t count) { _apps = apps; _count = count; }
void reset() { _sel = 0; _scrollY = 0; }

void render() {
    TFT_eSPI& tft = TftEngine::tft();
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Apps");

    for (uint8_t i = 0; i < _count; i++) {
        int16_t col = i % COLS;
        int16_t row = i / COLS;
        int16_t x = col * CELL_W + 3;
        int16_t y = 22 + row * CELL_H - _scrollY;

        if (y + CELL_H < 20 || y > TFT_H) continue;

        bool selected = (i == _sel);
        uint16_t bg = selected ? T.primary : T.surface;
        uint16_t fg = selected ? T.bg : T.text;

        tft.fillRoundRect(x, y, CELL_W - 3, CELL_H - 3, 5, bg);
        if (selected)
            tft.drawRoundRect(x, y, CELL_W - 3, CELL_H - 3, 5, T.secondary);

        // Icon (large char)
        tft.setTextColor(fg);
        tft.setTextSize(2);
        int16_t iconX = x + (CELL_W - 12) / 2 - 6;
        tft.drawString(_apps[i]->getIconChar(), iconX, y + 5);

        // Label
        tft.setTextSize(1);
        const char* title = _apps[i]->getTitle();
        int16_t lx = x + (CELL_W - strlen(title) * 6) / 2 - 3;
        lx = max((int16_t)(x + 1), lx);
        tft.drawString(title, lx, y + CELL_H - 14);
    }
}

int8_t onButton(const ButtonEvent& ev) {
    uint8_t rows = (_count + COLS - 1) / COLS;
    if (ev.type == ButtonEvent::LEFT_SINGLE) {
        _sel = (_sel + 1) % _count;
        // Auto-scroll
        int16_t row = _sel / COLS;
        _scrollY = max(0, (int)(row * CELL_H) - 20);
    }
    if (ev.type == ButtonEvent::LEFT_DOUBLE) {
        _sel = (_sel - 1 + _count) % _count;
        int16_t row = _sel / COLS;
        _scrollY = max(0, (int)(row * CELL_H) - 20);
    }
    if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        return _sel;
    }
    return -1;
}

} // namespace AppDrawer
