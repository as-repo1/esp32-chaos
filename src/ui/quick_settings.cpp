#include "quick_settings.h"
#include "../display/tft_engine.h"
#include "../storage/config_store.h"
#include "toast.h"
#include "../../include/config.h"
#include <WiFi.h>

static int8_t _sel = 0;  // 0=theme, 1=brightness
static const char* ITEMS[] = {"Theme", "Brightness", "WiFi", "About"};
static const uint8_t ITEM_COUNT = 4;

namespace QuickSettings {

void render() {
    TFT_eSPI& tft = TftEngine::tft();
    const ThemePalette& T = theme();

    TftEngine::fillScreen();
    TftEngine::drawHeader("Quick Settings");

    for (uint8_t i = 0; i < ITEM_COUNT; i++) {
        int16_t y = 28 + i * 28;
        bool sel = (i == _sel);
        tft.fillRoundRect(4, y, TFT_W - 8, 24, 3, sel ? T.primary : T.surface);
        tft.setTextColor(sel ? T.bg : T.text);
        tft.setTextSize(1);
        tft.drawString(ITEMS[i], 12, y + 7);

        // Value
        char val[32] = "";
        if (i == 0) snprintf(val, sizeof val, "%s", THEMES[g_activeTheme].name);
        if (i == 1) snprintf(val, sizeof val, "%d%%", g_cfg.brightness * 100 / 255);
        if (i == 2) snprintf(val, sizeof val, "%s", WiFi.status() == WL_CONNECTED ? "Connected" : "Offline");
        if (i == 3) snprintf(val, sizeof val, "v%s", NANODECK_VER);

        tft.setTextColor(sel ? T.bg : T.secondary);
        tft.drawString(val, TFT_W - strlen(val) * 6 - 8, y + 7);
    }
}

void onButton(const ButtonEvent& ev) {
    if (ev.type == ButtonEvent::LEFT_SINGLE)  _sel = (_sel + 1) % ITEM_COUNT;
    if (ev.type == ButtonEvent::LEFT_DOUBLE)  _sel = (_sel - 1 + ITEM_COUNT) % ITEM_COUNT;
    if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        if (_sel == 0) {
            // Cycle theme
            g_activeTheme = (ThemeId)(((int)g_activeTheme + 1) % THEME_COUNT);
            g_cfg.theme = g_activeTheme;
            ConfigStore::save(g_cfg);
            Toast::show(THEMES[g_activeTheme].name);
        } else if (_sel == 1) {
            // Cycle brightness
            g_cfg.brightness = (g_cfg.brightness + 64) % 256 + (g_cfg.brightness == 192 ? 63 : 0);
            if (g_cfg.brightness < 64) g_cfg.brightness = 64;
            TftEngine::setBrightness(g_cfg.brightness);
            ConfigStore::save(g_cfg);
        }
    }
}

} // namespace QuickSettings
