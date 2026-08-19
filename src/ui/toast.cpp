#include "toast.h"
#include "../../include/config.h"
static char _msg[48] = "";
static uint32_t _expiry = 0;
namespace Toast {
void show(const char* msg, uint32_t durationMs) {
    strlcpy(_msg, msg, sizeof _msg);
    _expiry = millis() + durationMs;
}
void render(TFT_eSPI& tft) {
    if (!_msg[0] || millis() > _expiry) { _msg[0] = 0; return; }
    const ThemePalette& T = theme();
    int16_t tw = strlen(_msg) * 6 + 14;
    int16_t tx = (TFT_W - tw) / 2;
    tft.fillRoundRect(tx, TFT_H - 24, tw, 16, 4, T.secondary);
    tft.setTextColor(T.bg);
    tft.setTextSize(1);
    tft.drawString(_msg, tx + 7, TFT_H - 20);
}
}
