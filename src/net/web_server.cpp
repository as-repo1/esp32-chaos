#include "web_server.h"
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include "../storage/config_store.h"
#include "../sensors/zambretti.h"
#include <Update.h>
#include "../../include/config.h"

static AsyncWebServer  _server(80);
static AsyncWebSocket  _ws("/ws");
static uint32_t        _lastBroadcast = 0;

namespace WebServer {

// ── WebSocket events ─────────────────────────────────────────────────────────
static void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
    if (type == WS_EVT_CONNECT) {
        Serial.printf("[WS] client #%u connected\n", client->id());
        broadcastSensorData();  // send current data on connect
    } else if (type == WS_EVT_DISCONNECT) {
        Serial.printf("[WS] client #%u disconnected\n", client->id());
    }
}

void broadcastSensorData() {
    if (_ws.count() == 0) return;

    JsonDocument doc;
    doc["temp"]     = g_sensor.temperature;
    doc["humidity"] = g_sensor.humidity;
    doc["pressure"] = g_sensor.pressure;
    doc["zambretti"]= Zambretti::forecastLabel(g_sensor.zambretti);
    doc["trend"]    = g_sensor.trend;
    doc["cpu"]      = g_sysstat.cpuPercent;
    doc["ram"]      = g_sysstat.ramPercent;
    doc["disk"]     = g_sysstat.diskPercent;
    doc["theme"]    = (int)g_activeTheme;

    String json;
    serializeJson(doc, json);
    _ws.textAll(json);
}

void begin() {
    // ── Serve static files from SPIFFS /www/ ─────────────────────────────────
    _server.serveStatic("/", SPIFFS, "/www/").setDefaultFile("index.html");

    // ── REST: GET /api/config ─────────────────────────────────────────────────
    _server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
        JsonDocument doc;
        doc["ssid"]       = g_cfg.ssid;
        doc["serverIP"]   = g_cfg.serverIP;
        doc["serverPort"] = g_cfg.serverPort;
        doc["theme"]      = (int)g_cfg.theme;
        doc["brightness"] = g_cfg.brightness;
        doc["pomWork"]    = g_cfg.pomWorkMin;
        doc["pomBreak"]   = g_cfg.pomBreakMin;

        JsonArray tasks = doc["tasks"].to<JsonArray>();
        for (int i = 0; i < g_cfg.taskCount; i++) {
            auto t = tasks.add<JsonObject>();
            t["text"] = g_cfg.tasks[i];
            t["done"] = g_cfg.taskDone[i];
        }
        JsonArray macros = doc["macros"].to<JsonArray>();
        for (int i = 0; i < 6; i++) {
            auto m = macros.add<JsonObject>();
            m["name"]     = g_cfg.macros[i].name;
            m["icon"]     = g_cfg.macros[i].icon;
            m["endpoint"] = g_cfg.macros[i].endpoint;
            m["active"]   = g_cfg.macros[i].active;
        }

        String out; serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // ── REST: POST /api/config ────────────────────────────────────────────────
    _server.on("/api/config", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t, size_t) {
            JsonDocument doc;
            if (deserializeJson(doc, data, len)) {
                req->send(400, "application/json", "{\"error\":\"bad json\"}");
                return;
            }
            if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
                if (doc["ssid"].is<const char*>())     strlcpy(g_cfg.ssid,     doc["ssid"],     sizeof g_cfg.ssid);
                if (doc["password"].is<const char*>()) strlcpy(g_cfg.password, doc["password"], sizeof g_cfg.password);
                if (doc["serverIP"].is<const char*>()) strlcpy(g_cfg.serverIP, doc["serverIP"], sizeof g_cfg.serverIP);
                if (doc["serverPort"].is<int>())       g_cfg.serverPort = doc["serverPort"];
                if (doc["theme"].is<int>())            { g_cfg.theme = (ThemeId)(int)doc["theme"]; g_activeTheme = g_cfg.theme; }
                if (doc["brightness"].is<int>())       g_cfg.brightness = doc["brightness"];
                if (doc["pomWork"].is<int>())          g_cfg.pomWorkMin  = doc["pomWork"];
                if (doc["pomBreak"].is<int>())         g_cfg.pomBreakMin = doc["pomBreak"];

                // Tasks
                if (doc["tasks"].is<JsonArray>()) {
                    int i = 0;
                    for (auto t : doc["tasks"].as<JsonArray>()) {
                        if (i >= 10) break;
                        strlcpy(g_cfg.tasks[i], t["text"] | "", 64);
                        g_cfg.taskDone[i] = t["done"] | false;
                        i++;
                    }
                    g_cfg.taskCount = i;
                }

                ConfigStore::save(g_cfg);
                xSemaphoreGive(g_cfgMtx);
            }
            req->send(200, "application/json", "{\"ok\":true}");
        }
    );

    // ── REST: GET /api/sensors (snapshot) ────────────────────────────────────
    _server.on("/api/sensors", HTTP_GET, [](AsyncWebServerRequest* req) {
        JsonDocument doc;
        doc["temp"]     = g_sensor.temperature;
        doc["humidity"] = g_sensor.humidity;
        doc["pressure"] = g_sensor.pressure;
        doc["altitude"] = g_sensor.altitude;
        doc["forecast"] = Zambretti::forecastLabel(g_sensor.zambretti);
        doc["trend"]    = g_sensor.trend;
        String out; serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // ── REST: POST /api/macro/:id/trigger ───────────────────────────────────
    _server.on("/api/macro", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t, size_t) {
            JsonDocument doc;
            deserializeJson(doc, data, len);
            int idx = doc["id"] | -1;
            if (idx < 0 || idx >= 6 || !g_cfg.macros[idx].active) {
                req->send(400, "application/json", "{\"error\":\"invalid macro\"}");
                return;
            }
            // Fire macro (just confirm — actual HTTP call happens from device side)
            req->send(200, "application/json", "{\"ok\":true}");
        }
    );

    // ── OTA: firmware upload endpoint ────────────────────────────────────────
    _server.on("/api/ota", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            req->send(Update.hasError() ? 500 : 200,
                      "application/json",
                      Update.hasError() ? "{\"error\":\"ota failed\"}" : "{\"ok\":true,\"rebooting\":true}");
            if (!Update.hasError()) {
                delay(500);
                ESP.restart();
            }
        },
        [](AsyncWebServerRequest* req, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
            if (!index) {
                if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { Update.printError(Serial); }
            }
            if (!Update.hasError()) { Update.write(data, len); }
            if (final) {
                if (!Update.end(true)) { Update.printError(Serial); }
            }
        }
    );

    // ── WebSocket ─────────────────────────────────────────────────────────────
    _ws.onEvent(onWsEvent);
    _server.addHandler(&_ws);

    // ── 404 handler ───────────────────────────────────────────────────────────
    _server.onNotFound([](AsyncWebServerRequest* req) {
        req->send(404, "text/plain", "Not found");
    });

    _server.begin();
    Serial.printf("[WebServer] started on port 80\n");
}

void loop() {
    uint32_t now = millis();
    _ws.cleanupClients();
    // Push live sensor data to WS every 2 seconds
    if (now - _lastBroadcast >= 2000) {
        _lastBroadcast = now;
        broadcastSensorData();
    }
}

} // namespace WebServer
