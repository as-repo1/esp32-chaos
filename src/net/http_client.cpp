/*
 * HttpClient — fetches data from the local server (192.168.1.12)
 *
 * Expected endpoints on your local server:
 *   GET /api/sysstat  → {"cpu":12.4,"ram":45.2,"disk":60.1,"rxKbps":150,"txKbps":80}
 *   GET /api/media    → {"title":"Song","artist":"Artist","playing":true,"position":60,"duration":240}
 *   GET /api/docker   → [{"name":"nginx","status":"running"},{"name":"db","status":"exited"}]
 *   GET /api/ping     → {"pingLocal":2,"pingNet":18}
 *
 * Adjust these to match your actual server API.
 */
#include "http_client.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../../include/config.h"

static String buildURL(const char* path) {
    char url[128];
    snprintf(url, sizeof url, "http://%s:%d%s", g_cfg.serverIP, g_cfg.serverPort, path);
    return String(url);
}

static String httpGet(const char* path) {
    HTTPClient http;
    http.begin(buildURL(path));
    http.setTimeout(4000);
    int code = http.GET();
    String body = "";
    if (code == 200) body = http.getString();
    http.end();
    return body;
}

namespace HttpClient {

void fetchSysStats() {
    String body = httpGet("/api/sysstat");
    if (body.isEmpty()) { g_sysstat.available = false; return; }

    JsonDocument doc;
    if (deserializeJson(doc, body)) return;

    if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_sysstat.cpuPercent  = doc["cpu"]     | 0.0f;
        g_sysstat.ramPercent  = doc["ram"]     | 0.0f;
        g_sysstat.diskPercent = doc["disk"]    | 0.0f;
        g_sysstat.netRxKbps   = doc["rxKbps"]  | 0.0f;
        g_sysstat.netTxKbps   = doc["txKbps"]  | 0.0f;
        g_sysstat.updatedAt   = millis();
        g_sysstat.available   = true;
        xSemaphoreGive(g_netMtx);
    }
}

void fetchMediaInfo() {
    String body = httpGet("/api/media");
    if (body.isEmpty()) { g_media.available = false; return; }

    JsonDocument doc;
    if (deserializeJson(doc, body)) return;

    if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
        strlcpy(g_media.title,  doc["title"]  | "—", sizeof g_media.title);
        strlcpy(g_media.artist, doc["artist"] | "",  sizeof g_media.artist);
        g_media.playing   = doc["playing"]  | false;
        g_media.position  = doc["position"] | 0;
        g_media.duration  = doc["duration"] | 0;
        g_media.updatedAt = millis();
        g_media.available = true;
        xSemaphoreGive(g_netMtx);
    }
}

void fetchDockerStatus() {
    String body = httpGet("/api/docker");
    if (body.isEmpty()) return;

    JsonDocument doc;
    if (deserializeJson(doc, body)) return;

    if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_dockerCount = 0;
        for (auto c : doc.as<JsonArray>()) {
            if (g_dockerCount >= 8) break;
            strlcpy(g_docker[g_dockerCount].name,   c["name"]   | "?", 32);
            strlcpy(g_docker[g_dockerCount].status, c["status"] | "?", 16);
            g_dockerCount++;
        }
        xSemaphoreGive(g_netMtx);
    }
}

void fetchNetStats() {
    String body = httpGet("/api/ping");
    if (body.isEmpty()) return;

    JsonDocument doc;
    if (deserializeJson(doc, body)) return;

    if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(10)) == pdTRUE) {
        g_net.pingLocal  = doc["pingLocal"] | -1;
        g_net.pingNet    = doc["pingNet"]   | -1;
        g_net.rssi       = WiFi.RSSI();
        g_net.updatedAt  = millis();
        xSemaphoreGive(g_netMtx);
    }
}

bool postMacro(const char* endpoint) {
    HTTPClient http;
    http.begin(endpoint);
    http.setTimeout(5000);
    http.addHeader("Content-Type", "application/json");
    int code = http.POST("{}");
    http.end();
    return (code >= 200 && code < 300);
}

} // namespace HttpClient
