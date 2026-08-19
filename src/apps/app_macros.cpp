#include "app_macros.h"
#include "../display/tft_engine.h"
#include "../net/http_client.h"
#include "../ui/toast.h"
#include "../../include/config.h"

void AppMacros::onButtonLeft(bool d) {
    if (!d) _sel = (_sel + 1) % 6;
    else    _sel = (_sel - 1 + 6) % 6;
}
void AppMacros::onButtonRight(bool l) {
    if (!g_cfg.macros[_sel].active) return;
    Toast::show("Firing macro...");
    HttpClient::postMacro(g_cfg.macros[_sel].endpoint);
    Toast::show("Macro sent!");
}

void AppMacros::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Macro Deck");

    // 2x3 grid
    for (int i = 0; i < 6; i++) {
        int16_t col = i % 2, row = i / 2;
        int16_t x = col * (TFT_W/2) + 4;
        int16_t y = 22 + row * 44;
        bool sel = (i == _sel);
        bool act = g_cfg.macros[i].active;

        tft.fillRoundRect(x, y, TFT_W/2 - 8, 40, 5,
                          sel ? T.primary : (act ? T.surface : T.bg));
        tft.drawRoundRect(x, y, TFT_W/2 - 8, 40, 5, sel ? T.secondary : T.dim);

        // Icon
        tft.setTextColor(sel ? T.bg : (act ? T.primary : T.dim));
        tft.setTextSize(2);
        tft.drawString(act ? g_cfg.macros[i].icon : "?", x + 6, y + 6);

        // Name
        tft.setTextSize(1);
        tft.setTextColor(sel ? T.bg : (act ? T.text : T.dim));
        char name[10]; strlcpy(name, g_cfg.macros[i].name, 10);
        tft.drawString(name, x + 4, y + 28);
    }
}
