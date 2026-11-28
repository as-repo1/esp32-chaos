import sys

with open('src/apps/apps_system.cpp', 'r') as f:
    content = f.read()

# Add include
include_target = '#include "apps_system.h"'
if include_target in content:
    content = content.replace(include_target, include_target + '\n#include <qrcode.h>')

target = '''// ══════════════════════════════════════════════════════════════════════════════
// AppNetwork
// ══════════════════════════════════════════════════════════════════════════════
void AppNetwork::onButtonRight(bool isLong) {
    char msg[48];
    snprintf(msg, sizeof(msg), "IP: %s", WiFi.localIP().toString().c_str());
    DisplayManager::showToast(msg, 3000);
}

void AppNetwork::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("WiFi & Web API");

    spr.setTextColor(WiFi.status() == WL_CONNECTED ? T.primary : T.accent);
    spr.setTextSize(1);
    spr.drawString(WiFi.status() == WL_CONNECTED ? "Status: Connected" : "Status: Offline", 6, 24);

    spr.setTextColor(T.text);
    char ssidStr[36];
    snprintf(ssidStr, sizeof(ssidStr), "SSID: %s", g_cfg.ssid[0] ? g_cfg.ssid : "NanoDeck-AP");
    spr.drawString(ssidStr, 6, 38);

    char ip[32];
    snprintf(ip, sizeof(ip), "IP: %s", WiFi.localIP().toString().c_str());
    spr.drawString(ip, 6, 52);

    int32_t rssi = WiFi.RSSI();
    char rssiStr[24];
    snprintf(rssiStr, sizeof(rssiStr), "Signal: %d dBm", (int)rssi);
    spr.setTextColor(T.secondary);
    spr.drawString(rssiStr, 6, 66);
    float rssiPct = constrain((rssi + 100) / 50.0f, 0.0f, 1.0f);
    DisplayManager::drawProgressBar(6, 78, TFT_W - 12, 6, rssiPct, T.secondary);

    spr.drawFastHLine(6, 92, TFT_W - 12, T.dim);

    char gw[32];
    snprintf(gw, sizeof(gw), "Gateway: %s", WiFi.gatewayIP().toString().c_str());
    spr.setTextColor(T.text);
    spr.drawString(gw, 6, 100);

    char mac[32];
    snprintf(mac, sizeof(mac), "MAC: %s", WiFi.macAddress().c_str());
    spr.setTextColor(T.dim);
    spr.drawString(mac, 6, 116);

    spr.setTextColor(T.accent);
    spr.drawString("Web API: Port 80 [OK]", 6, 132);
}'''

replacement = '''// ══════════════════════════════════════════════════════════════════════════════
// AppNetwork
// ══════════════════════════════════════════════════════════════════════════════
void AppNetwork::onButtonLeft(bool isHold) {
    if (isHold) _page = (_page + 2) % 3;
    else        _page = (_page + 1) % 3;
}

void AppNetwork::onButtonRight(bool isLong) {
    if (_page == 0) {
        char msg[48];
        snprintf(msg, sizeof(msg), "IP: %s", WiFi.localIP().toString().c_str());
        DisplayManager::showToast(msg, 3000);
    } else {
        _page = (_page + 1) % 3;
    }
}

void AppNetwork::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (_page == 0) {
        DisplayManager::drawHeader("WiFi & Web API");

        spr.setTextColor(WiFi.status() == WL_CONNECTED ? T.primary : T.accent);
        spr.setTextSize(1);
        spr.drawString(WiFi.status() == WL_CONNECTED ? "Status: Connected" : "Status: Offline", 6, 24);

        spr.setTextColor(T.text);
        char ssidStr[36];
        snprintf(ssidStr, sizeof(ssidStr), "SSID: %s", g_cfg.ssid[0] ? g_cfg.ssid : "NanoDeck-AP");
        spr.drawString(ssidStr, 6, 38);

        char ip[32];
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(ip, sizeof(ip), "IP: %s", WiFi.localIP().toString().c_str());
        } else {
            snprintf(ip, sizeof(ip), "IP: %s", WiFi.softAPIP().toString().c_str());
        }
        spr.drawString(ip, 6, 52);

        int32_t rssi = WiFi.RSSI();
        char rssiStr[24];
        snprintf(rssiStr, sizeof(rssiStr), "Signal: %d dBm", (int)rssi);
        spr.setTextColor(T.secondary);
        spr.drawString(rssiStr, 6, 66);
        float rssiPct = constrain((rssi + 100) / 50.0f, 0.0f, 1.0f);
        DisplayManager::drawProgressBar(6, 78, TFT_W - 12, 6, rssiPct, T.secondary);

        spr.drawFastHLine(6, 92, TFT_W - 12, T.dim);

        char gw[32];
        snprintf(gw, sizeof(gw), "Gateway: %s", WiFi.gatewayIP().toString().c_str());
        spr.setTextColor(T.text);
        spr.drawString(gw, 6, 100);

        char mac[32];
        snprintf(mac, sizeof(mac), "MAC: %s", WiFi.macAddress().c_str());
        spr.setTextColor(T.dim);
        spr.drawString(mac, 6, 116);

        spr.setTextColor(T.accent);
        spr.drawString("Web API: Port 80 [OK]", 6, 132);
    } else if (_page == 1) {
        DisplayManager::drawHeader("Web UI QR Code");
        
        char url[64];
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(url, sizeof(url), "http://%s", WiFi.localIP().toString().c_str());
        } else {
            snprintf(url, sizeof(url), "http://%s", WiFi.softAPIP().toString().c_str());
        }
        
        QRCode qrcode;
        uint8_t qrcodeData[qrcode_getBufferSize(3)];
        qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, url);

        int scale = 3;
        int offsetX = (TFT_W - (qrcode.size * scale)) / 2;
        int offsetY = 24;

        spr.fillRect(offsetX - 4, offsetY - 4, (qrcode.size * scale) + 8, (qrcode.size * scale) + 8, TFT_WHITE);
        
        for (uint8_t y = 0; y < qrcode.size; y++) {
            for (uint8_t x = 0; x < qrcode.size; x++) {
                if (qrcode_getModule(&qrcode, x, y)) {
                    spr.fillRect(offsetX + (x * scale), offsetY + (y * scale), scale, scale, TFT_BLACK);
                }
            }
        }
        
        spr.setTextColor(T.primary);
        spr.setTextSize(1);
        spr.drawString("Scan to Open", (TFT_W - 72) / 2, 120);
        spr.setTextColor(T.dim);
        spr.drawString(url, (TFT_W - strlen(url)*6) / 2, 134);
    } else if (_page == 2) {
        DisplayManager::drawHeader("GitHub Repo");
        
        const char* url = "https://github.com/the-chaos-genius/nanoDeck-esp32";
        
        QRCode qrcode;
        uint8_t qrcodeData[qrcode_getBufferSize(5)];
        qrcode_initText(&qrcode, qrcodeData, 5, ECC_LOW, url);

        int scale = 2;
        int offsetX = (TFT_W - (qrcode.size * scale)) / 2;
        int offsetY = 28;

        spr.fillRect(offsetX - 4, offsetY - 4, (qrcode.size * scale) + 8, (qrcode.size * scale) + 8, TFT_WHITE);
        
        for (uint8_t y = 0; y < qrcode.size; y++) {
            for (uint8_t x = 0; x < qrcode.size; x++) {
                if (qrcode_getModule(&qrcode, x, y)) {
                    spr.fillRect(offsetX + (x * scale), offsetY + (y * scale), scale, scale, TFT_BLACK);
                }
            }
        }
        
        spr.setTextColor(T.primary);
        spr.setTextSize(1);
        spr.drawString("Scan for Source", (TFT_W - 90) / 2, 114);
        spr.setTextColor(T.dim);
        spr.drawString("nanoDeck-esp32", (TFT_W - 14*6) / 2, 128);
    }

    // Page indicators
    for (uint8_t i = 0; i < 3; i++) {
        uint16_t c = (i == _page) ? T.primary : T.dim;
        spr.fillCircle(TFT_W / 2 - (3 * 8) / 2 + i * 8 + 4, TFT_H - 8, 2, c);
    }
}'''

if target in content:
    with open('src/apps/apps_system.cpp', 'w') as f:
        f.write(content.replace(target, replacement))
    print("Patched apps_system.cpp")
else:
    print("Target not found.")
