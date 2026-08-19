#include "app_sysstat.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"

void AppSysstat::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("System Stats");

    if (!g_sysstat.available) {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("Server unavailable", 4, 60);
        char url[48];
        snprintf(url, sizeof url, "%s:%d", g_cfg.serverIP, g_cfg.serverPort);
        tft.drawString(url, 4, 74);
        return;
    }

    auto drawStat = [&](const char* lbl, float pct, uint16_t col, int16_t y) {
        tft.setTextColor(T.text);
        tft.setTextSize(1);
        tft.drawString(lbl, 4, y);
        char val[8];
        snprintf(val, sizeof val, "%.0f%%", pct);
        tft.setTextColor(col);
        tft.drawString(val, TFT_W - strlen(val) * 6 - 4, y);
        TftEngine::drawProgressBar(4, y + 10, TFT_W - 8, 8, pct / 100.0f, col);
    };

    drawStat("CPU",  g_sysstat.cpuPercent,  T.primary,   24);
    drawStat("RAM",  g_sysstat.ramPercent,  T.secondary, 50);
    drawStat("Disk", g_sysstat.diskPercent, T.accent,    76);

    // Network throughput
    tft.drawFastHLine(4, 100, TFT_W - 8, T.dim);
    tft.setTextColor(T.secondary);
    tft.setTextSize(1);
    char netbuf[32];
    snprintf(netbuf, sizeof netbuf, "Rx: %.0f kb/s", g_sysstat.netRxKbps);
    tft.drawString(netbuf, 4, 106);
    snprintf(netbuf, sizeof netbuf, "Tx: %.0f kb/s", g_sysstat.netTxKbps);
    tft.drawString(netbuf, 4, 118);

    // ESP32 heap
    tft.setTextColor(T.dim);
    char heap[24];
    snprintf(heap, sizeof heap, "ESP free: %dkB", (int)(ESP.getFreeHeap() / 1024));
    tft.drawString(heap, 4, 134);
}
