#include "app_network.h"
#include "../display/tft_engine.h"
#include "../../include/config.h"
#include <WiFi.h>

void AppNetwork::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Network");

    // WiFi info
    tft.setTextColor(T.primary);
    tft.setTextSize(1);
    tft.drawString(WiFi.status() == WL_CONNECTED ? "Connected" : "Offline", 4, 24);

    tft.setTextColor(T.text);
    char ip[24];
    snprintf(ip, sizeof ip, "IP: %s", WiFi.localIP().toString().c_str());
    tft.drawString(ip, 4, 36);

    // RSSI bars
    int32_t rssi = WiFi.RSSI();
    char rssiStr[16];
    snprintf(rssiStr, sizeof rssiStr, "RSSI: %d dBm", (int)rssi);
    tft.setTextColor(T.secondary);
    tft.drawString(rssiStr, 4, 48);
    float rssiPct = constrain((rssi + 100) / 50.0f, 0.0f, 1.0f);
    TftEngine::drawProgressBar(4, 58, TFT_W - 8, 6, rssiPct, T.secondary);

    tft.drawFastHLine(4, 72, TFT_W - 8, T.dim);

    // Ping
    tft.setTextColor(T.text);
    char pbuf[24];
    if (g_net.pingLocal >= 0) snprintf(pbuf, sizeof pbuf, "Local: %dms", (int)g_net.pingLocal);
    else strlcpy(pbuf, "Local: timeout", sizeof pbuf);
    tft.drawString(pbuf, 4, 78);

    if (g_net.pingNet >= 0) snprintf(pbuf, sizeof pbuf, "Internet: %dms", (int)g_net.pingNet);
    else strlcpy(pbuf, "Internet: timeout", sizeof pbuf);
    tft.drawString(pbuf, 4, 92);

    // MAC
    tft.setTextColor(T.dim);
    char mac[24];
    snprintf(mac, sizeof mac, "MAC: %s", WiFi.macAddress().c_str());
    tft.drawString(mac, 4, 112);

    // Server status
    char srv[40];
    snprintf(srv, sizeof srv, "Server: %s:%d", g_cfg.serverIP, g_cfg.serverPort);
    tft.drawString(srv, 4, 126);
}
