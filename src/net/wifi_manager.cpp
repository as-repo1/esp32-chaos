#include "wifi_manager.h"
#include <WiFi.h>
#include "../../include/config.h"

namespace WiFiManager {

void begin() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(g_cfg.ssid, g_cfg.password);

    uint32_t start = millis();
    Serial.print("[WiFi] connecting");
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
        delay(500);
        Serial.print('.');
    }
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[WiFi] connected: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("\n[WiFi] failed — running offline");
        // Start AP fallback for config
        WiFi.mode(WIFI_AP);
        WiFi.softAP("NanoDeck-Setup", "nanodeck123");
        Serial.printf("[WiFi] AP: %s\n", WiFi.softAPIP().toString().c_str());
    }
}

void maintain() {
    static uint32_t lastCheck = 0;
    uint32_t now = millis();
    if (now - lastCheck < 30000) return;
    lastCheck = now;
    if (WiFi.status() != WL_CONNECTED && strlen(g_cfg.ssid) > 0) {
        Serial.println("[WiFi] reconnecting...");
        WiFi.reconnect();
    }
}

bool connected() { return WiFi.status() == WL_CONNECTED; }

} // namespace WiFiManager
