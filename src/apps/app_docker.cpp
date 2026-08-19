#include "app_docker.h"
#include "../display/tft_engine.h"
#include "../net/http_client.h"
#include "../ui/toast.h"
#include "../../include/config.h"

void AppDocker::onButtonLeft(bool d) {
    if (g_dockerCount == 0) return;
    if (!d) _sel = (_sel + 1) % g_dockerCount;
    else    _sel = (_sel - 1 + g_dockerCount) % g_dockerCount;
}

void AppDocker::onButtonRight(bool l) {
    if (g_dockerCount == 0 || _sel >= g_dockerCount) return;
    char ep[128];
    snprintf(ep, sizeof ep, "http://%s:%d/api/docker/%s/restart",
             g_cfg.serverIP, g_cfg.serverPort, g_docker[_sel].name);
    Toast::show("Restarting...");
    HttpClient::postMacro(ep);
}

void AppDocker::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Docker");

    if (g_dockerCount == 0) {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("No containers", 4, 80);
        return;
    }

    for (uint8_t i = 0; i < g_dockerCount && i < 6; i++) {
        int16_t y = 22 + i * 22;
        bool sel = (i == (uint8_t)_sel);
        tft.fillRoundRect(2, y, TFT_W - 4, 20, 3, sel ? T.primary : T.surface);

        // Status dot
        bool running = strncmp(g_docker[i].status, "running", 7) == 0;
        bool restart = strncmp(g_docker[i].status, "restart", 7) == 0;
        uint16_t dotCol = running ? T.secondary : (restart ? T.accent : T.dim);
        tft.fillCircle(10, y + 10, 4, dotCol);

        // Name
        tft.setTextSize(1);
        tft.setTextColor(sel ? T.bg : T.text);
        char name[20]; strlcpy(name, g_docker[i].name, 20);
        tft.drawString(name, 18, y + 5);

        // Status tag
        tft.setTextColor(sel ? T.bg : dotCol);
        tft.drawString(g_docker[i].status, TFT_W - strlen(g_docker[i].status) * 6 - 4, y + 5);
    }
}
