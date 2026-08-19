#include "app_clock.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"
#include <time.h>

void AppClock::onButtonLeft(bool isDouble) { _face = (_face + 1) % 2; }

void AppClock::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Clock");

    struct tm ti;
    if (!getLocalTime(&ti)) {
        tft.setTextColor(T.dim);
        tft.drawString("No NTP sync", 20, 80);
        return;
    }

    if (_face == 0) {
        // ── Digital face ─────────────────────────────────────────────────────
        char hhmm[6], ss[3], ampm[3];
        bool is12 = false;
        int hr = ti.tm_hour;
        snprintf(ss, sizeof ss, "%02d", ti.tm_sec);

        tft.setTextSize(3);
        tft.setTextColor(T.primary);
        char tbuf[6];
        snprintf(tbuf, sizeof tbuf, "%02d:%02d", hr, ti.tm_min);
        int16_t tx = (TFT_W - 5 * 18) / 2;
        tft.drawString(tbuf, tx, 32);

        tft.setTextSize(2);
        tft.setTextColor(T.secondary);
        tft.drawString(ss, (TFT_W - 12) / 2, 62);

        tft.drawFastHLine(10, 82, TFT_W - 20, T.dim);

        // Date block
        const char* days[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
        const char* months[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        tft.setTextSize(1);
        tft.setTextColor(T.text);
        char dateBuf[32];
        snprintf(dateBuf, sizeof dateBuf, "%s", days[ti.tm_wday]);
        tft.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 90);
        snprintf(dateBuf, sizeof dateBuf, "%d %s %04d", ti.tm_mday, months[ti.tm_mon], ti.tm_year + 1900);
        tft.setTextColor(T.secondary);
        tft.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 104);

        // Seconds progress bar
        TftEngine::drawProgressBar(10, 122, TFT_W - 20, 6, ti.tm_sec / 59.0f, T.primary);

    } else {
        // ── Retro LCD face ────────────────────────────────────────────────────
        tft.setTextColor(T.dim);
        tft.setTextSize(3);
        tft.drawString("88:88", (TFT_W - 5 * 18) / 2, 32);  // ghost digits
        tft.setTextColor(T.primary);
        char tbuf[6];
        snprintf(tbuf, sizeof tbuf, "%02d:%02d", ti.tm_hour, ti.tm_min);
        tft.drawString(tbuf, (TFT_W - 5 * 18) / 2, 32);

        tft.setTextSize(1);
        tft.setTextColor(T.dim);
        char dateBuf[16];
        snprintf(dateBuf, sizeof dateBuf, "%02d/%02d/%04d", ti.tm_mday, ti.tm_mon+1, ti.tm_year+1900);
        tft.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 70);
    }

    tft.setTextSize(1);
    tft.setTextColor(T.dim);
    tft.drawString("< face", 4, TFT_H - 10);
}

void AppClock::renderOLED(Adafruit_SSD1306& oled) {
    // OLED is handled by status bar — nothing extra needed
}
