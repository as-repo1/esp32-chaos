#include "boot_screen.h"
#include "../display/tft_engine.h"
#include "../display/oled_engine.h"
#include "../../include/config.h"
#include <TFT_eSPI.h>

namespace BootScreen {

void show() {
    TFT_eSPI& tft = TftEngine::tft();
    const ThemePalette& T = theme();

    tft.fillScreen(T.bg);

    // ── NanoDeck logo ────────────────────────────────────────────────────────
    tft.setTextColor(T.primary);
    tft.setTextSize(2);
    int16_t lx = (TFT_W - 9 * 12) / 2;  // approximate center for "NanoDeck"
    tft.drawString("NanoDeck", lx, 40);

    tft.setTextSize(1);
    tft.setTextColor(T.dim);
    tft.drawString("v" NANODECK_VER, 50, 62);

    // ── Decorative accent line ────────────────────────────────────────────────
    tft.drawFastHLine(10, 75, TFT_W - 20, T.secondary);
    tft.drawFastHLine(10, 76, TFT_W - 20, T.primary);

    // ── OLED: version + status ────────────────────────────────────────────────
    OledEngine::showCentered(NANODECK_NAME, "Booting...");

    // ── Animated loading bar ──────────────────────────────────────────────────
    int16_t barX = 14;
    int16_t barY = 130;
    int16_t barW = TFT_W - 28;
    int16_t barH = 8;

    tft.fillRoundRect(barX - 1, barY - 1, barW + 2, barH + 2, 3, T.surface);
    tft.drawRoundRect(barX - 1, barY - 1, barW + 2, barH + 2, 3, T.dim);

    for (int16_t i = 0; i <= barW; i++) {
        tft.fillRect(barX, barY, i, barH, T.primary);

        // Shimmer effect: brighter leading edge
        if (i > 0) tft.drawFastVLine(barX + i - 1, barY, barH, T.secondary);

        // Sub-label messages
        tft.fillRect(barX, barY + 12, barW, 8, T.bg);
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        if      (i < barW / 5)     tft.drawString("Loading config...", barX, barY + 12);
        else if (i < 2 * barW / 5) tft.drawString("Init sensors...",   barX, barY + 12);
        else if (i < 3 * barW / 5) tft.drawString("Init displays...",  barX, barY + 12);
        else if (i < 4 * barW / 5) tft.drawString("Connecting WiFi...",barX, barY + 12);
        else                        tft.drawString("Starting apps...",  barX, barY + 12);

        delay(12);
    }

    delay(400);
    tft.fillScreen(T.bg);
}

} // namespace BootScreen
