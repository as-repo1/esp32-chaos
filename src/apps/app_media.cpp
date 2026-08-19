#include "app_media.h"
#include "../display/tft_engine.h"
#include "../net/http_client.h"
#include "../ui/toast.h"
#include "../../include/config.h"

static void postMedia(const char* action) {
    char ep[128];
    snprintf(ep, sizeof ep, "http://%s:%d/api/media/%s",
             g_cfg.serverIP, g_cfg.serverPort, action);
    HttpClient::postMacro(ep);
}

void AppMedia::onButtonLeft(bool d) { postMedia(d ? "prev" : "next"); }
void AppMedia::onButtonRight(bool l) { postMedia(l ? "stop" : "toggle"); }

void AppMedia::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Media");

    if (!g_media.available) {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("No media source", 4, 70);
        return;
    }

    // Album art placeholder (coloured square)
    uint16_t artCol = g_media.playing ? T.primary : T.dim;
    tft.fillRoundRect(8, 22, 48, 48, 6, artCol);
    tft.fillRoundRect(14, 28, 36, 36, 4, T.surface);
    // Play/pause icon
    if (g_media.playing) {
        tft.fillTriangle(24, 36, 24, 52, 38, 44, T.primary);
    } else {
        tft.fillRect(22, 36, 6, 16, T.dim);
        tft.fillRect(32, 36, 6, 16, T.dim);
    }

    // Track info
    tft.setTextColor(T.primary);
    tft.setTextSize(1);
    char title[20]; strlcpy(title, g_media.title, 20);
    tft.drawString(title, 62, 26);
    tft.setTextColor(T.secondary);
    char artist[16]; strlcpy(artist, g_media.artist, 16);
    tft.drawString(artist, 62, 40);
    tft.setTextColor(T.dim);
    tft.drawString(g_media.playing ? "Playing" : "Paused", 62, 54);

    // Progress bar
    float pct = g_media.duration > 0 ? (float)g_media.position / g_media.duration : 0.0f;
    TftEngine::drawProgressBar(8, 76, TFT_W - 16, 6, pct, T.primary);

    // Time
    char timebuf[16];
    snprintf(timebuf, sizeof timebuf, "%u:%02u / %u:%02u",
             g_media.position / 60, g_media.position % 60,
             g_media.duration / 60, g_media.duration % 60);
    tft.setTextColor(T.dim);
    tft.drawString(timebuf, (TFT_W - strlen(timebuf) * 6) / 2, 86);

    // Controls legend
    tft.setTextColor(T.dim);
    tft.drawString("|<  < dbl  > play  >>", 0, TFT_H - 10);
}
