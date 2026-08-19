#include "network_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include "index_html_gz.h"
#include "../storage/storage_manager.h"
#include "../sensors/sensor_manager.h"
#include "../display/display_manager.h"
#include "ble_media.h"

static AsyncWebServer _server(80);
static AsyncWebSocket _ws("/ws");
static bool           _connected = false;

namespace NetworkManager {

static void registerWebRoutes() {
    // 1. Serve Root and index.html from SPIFFS (with auto gzip handling)
    _server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (SPIFFS.exists("/www/index.html.gz")) {
            AsyncWebServerResponse *res = req->beginResponse(SPIFFS, "/www/index.html.gz", "text/html");
            res->addHeader("Content-Encoding", "gzip");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
        } else if (SPIFFS.exists("/www/index.html")) {
            AsyncWebServerResponse *res = req->beginResponse(SPIFFS, "/www/index.html", "text/html");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
        } else {
            AsyncWebServerResponse *res = req->beginResponse_P(200, "text/html", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
            res->addHeader("Content-Encoding", "gzip");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
        }
    });

    _server.on("/index.html", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (SPIFFS.exists("/www/index.html.gz")) {
            AsyncWebServerResponse *res = req->beginResponse(SPIFFS, "/www/index.html.gz", "text/html");
            res->addHeader("Content-Encoding", "gzip");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
        } else if (SPIFFS.exists("/www/index.html")) {
            AsyncWebServerResponse *res = req->beginResponse(SPIFFS, "/www/index.html", "text/html");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
        } else {
            req->redirect("/");
        }
    });

    // 2. Static directory for other assets
    _server.serveStatic("/www", SPIFFS, "/www");

    // REST: POST /api/control?action=...
    _server.on("/api/control", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (req->hasParam("action")) {
            String act = req->getParam("action")->value();
            if (act == "reboot") {
                AsyncWebServerResponse *res = req->beginResponse(200, "application/json", "{\"status\":\"rebooting\"}");
                res->addHeader("Access-Control-Allow-Origin", "*");
                req->send(res);
                delay(500);
                ESP.restart();
                return;
            } else if (act == "dim") {
                DisplayManager::setBrightness(10);
            } else if (act == "play") {
                BleMedia::playPause();
            } else if (act == "next") {
                BleMedia::nextTrack();
            } else if (act == "prev") {
                BleMedia::prevTrack();
            } else if (act == "vol_up") {
                BleMedia::volumeUp();
            } else if (act == "vol_dn") {
                BleMedia::volumeDown();
            } else if (act == "mute") {
                BleMedia::mute();
            }
        }
        AsyncWebServerResponse *res = req->beginResponse(200, "application/json", "{\"status\":\"ok\"}");
        res->addHeader("Access-Control-Allow-Origin", "*");
        req->send(res);
    });

    // REST: GET /api/config
    _server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
        AsyncResponseStream* res = req->beginResponseStream("application/json");
        res->addHeader("Access-Control-Allow-Origin", "*");
        JsonDocument doc;
        
        if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
            doc["ssid"]          = g_cfg.ssid;
            doc["serverIP"]      = g_cfg.serverIP;
            doc["serverPort"]    = g_cfg.serverPort;
            doc["serverEnabled"] = g_cfg.serverEnabled;
            doc["theme"]         = (uint8_t)g_cfg.theme;
            doc["brightness"]    = g_cfg.brightness;
            doc["pomWork"]       = g_cfg.pomWorkMin;
            doc["pomBreak"]      = g_cfg.pomBreakMin;

            JsonArray tArr = doc["tasks"].to<JsonArray>();
            for (uint8_t i = 0; i < g_cfg.taskCount; i++) {
                JsonObject t = tArr.add<JsonObject>();
                t["text"] = g_cfg.tasks[i];
                t["done"] = g_cfg.taskDone[i];
            }

            JsonArray mArr = doc["macros"].to<JsonArray>();
            for (uint8_t i = 0; i < 6; i++) {
                JsonObject m = mArr.add<JsonObject>();
                m["name"]     = g_cfg.macros[i].name;
                m["icon"]     = g_cfg.macros[i].icon;
                m["endpoint"] = g_cfg.macros[i].endpoint;
                m["active"]   = g_cfg.macros[i].active;
            }
            xSemaphoreGive(g_cfgMtx);
        }

        serializeJson(doc, *res);
        req->send(res);
    });

    // REST: POST /api/config
    auto onConfigBody = [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
        JsonDocument doc;
        if (deserializeJson(doc, data, len)) {
            AsyncWebServerResponse *res = req->beginResponse(400, "application/json", "{\"error\":\"bad json\"}");
            res->addHeader("Access-Control-Allow-Origin", "*");
            req->send(res);
            return;
        }

        if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (doc["ssid"].is<const char*>()) strlcpy(g_cfg.ssid, doc["ssid"], sizeof(g_cfg.ssid));
            if (doc["password"].is<const char*>()) strlcpy(g_cfg.password, doc["password"], sizeof(g_cfg.password));
            if (doc["serverIP"].is<const char*>()) strlcpy(g_cfg.serverIP, doc["serverIP"], sizeof(g_cfg.serverIP));
            if (doc["serverPort"].is<uint16_t>()) g_cfg.serverPort = doc["serverPort"];
            if (doc["serverEnabled"].is<bool>()) g_cfg.serverEnabled = doc["serverEnabled"];
            
            if (doc["theme"].is<uint8_t>()) {
                g_cfg.theme = (ThemeId)(uint8_t)doc["theme"];
                g_activeTheme = g_cfg.theme;
            }
            
            if (doc["brightness"].is<uint8_t>()) {
                g_cfg.brightness = doc["brightness"];
                DisplayManager::setBrightness(g_cfg.brightness);
            }
            if (doc["pomWork"].is<uint16_t>()) g_cfg.pomWorkMin = doc["pomWork"];
            if (doc["pomBreak"].is<uint16_t>()) g_cfg.pomBreakMin = doc["pomBreak"];

            if (doc["tasks"].is<JsonArray>()) {
                g_cfg.taskCount = 0;
                for (JsonObject t : doc["tasks"].as<JsonArray>()) {
                    if (g_cfg.taskCount >= 10) break;
                    strlcpy(g_cfg.tasks[g_cfg.taskCount], t["text"] | "", sizeof(g_cfg.tasks[0]));
                    g_cfg.taskDone[g_cfg.taskCount] = t["done"] | false;
                    g_cfg.taskCount++;
                }
            }

            if (doc["macros"].is<JsonArray>()) {
                uint8_t i = 0;
                for (JsonObject m : doc["macros"].as<JsonArray>()) {
                    if (i >= 6) break;
                    strlcpy(g_cfg.macros[i].name, m["name"] | "", sizeof(g_cfg.macros[0].name));
                    strlcpy(g_cfg.macros[i].icon, m["icon"] | "?", sizeof(g_cfg.macros[0].icon));
                    strlcpy(g_cfg.macros[i].endpoint, m["endpoint"] | "", sizeof(g_cfg.macros[0].endpoint));
                    g_cfg.macros[i].active = m["active"] | false;
                    i++;
                }
            }

            StorageManager::saveConfig(g_cfg);
            xSemaphoreGive(g_cfgMtx);
        }
        AsyncWebServerResponse *res = req->beginResponse(200, "application/json", "{\"status\":\"ok\"}");
        res->addHeader("Access-Control-Allow-Origin", "*");
        req->send(res);
    };
    _server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest* req){}, nullptr, onConfigBody);

    // REST: GET /api/sensors
    _server.on("/api/sensors", HTTP_GET, [](AsyncWebServerRequest* req) {
        AsyncResponseStream* res = req->beginResponseStream("application/json");
        res->addHeader("Access-Control-Allow-Origin", "*");
        JsonDocument doc;
        
        if (xSemaphoreTake(g_sensorMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
            doc["temp"]      = g_sensor.temperature;
            doc["humidity"]  = g_sensor.humidity;
            doc["pressure"]  = g_sensor.pressure;
            doc["zambretti"] = SensorManager::getForecastLabel(g_sensor.zambretti);
            doc["trend"]     = g_sensor.trend;
            xSemaphoreGive(g_sensorMtx);
        }
        
        serializeJson(doc, *res);
        req->send(res);
    });

    // OTA Flash Endpoint
    _server.on("/api/ota", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            bool ok = !Update.hasError();
            AsyncWebServerResponse* res = req->beginResponse(ok ? 200 : 500, "text/plain", ok ? "OK" : "FAIL");
            res->addHeader("Connection", "close");
            req->send(res);
            if (ok) {
                delay(500);
                ESP.restart();
            }
        },
        [](AsyncWebServerRequest* /*req*/, const String& /*fn*/, size_t index, uint8_t* data, size_t len, bool final) {
            if (!index) {
                if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
            }
            if (Update.write(data, len) != len) Update.printError(Serial);
            if (final) {
                if (!Update.end(true)) Update.printError(Serial);
            }
        }
    );

    // WebSocket /ws
    _ws.onEvent([](AsyncWebSocket* /*srv*/, AsyncWebSocketClient* cl, AwsEventType t, void* /*arg*/, uint8_t* /*d*/, size_t /*l*/) {
        if (t == WS_EVT_CONNECT) {
            // Push initial state
            JsonDocument doc;
            
            if (xSemaphoreTake(g_sensorMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["temp"]      = g_sensor.temperature;
                doc["humidity"]  = g_sensor.humidity;
                doc["pressure"]  = g_sensor.pressure;
                doc["zambretti"] = SensorManager::getForecastLabel(g_sensor.zambretti);
                doc["trend"]     = g_sensor.trend;
                xSemaphoreGive(g_sensorMtx);
            }
            
            if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["cpu"]       = g_sysstat.cpuPercent;
                doc["ram"]       = g_sysstat.ramPercent;
                doc["disk"]      = g_sysstat.diskPercent;
                xSemaphoreGive(g_netMtx);
            }
            
            if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["theme"]     = (uint8_t)g_cfg.theme;
                xSemaphoreGive(g_cfgMtx);
            }
            
            char buf[512];
            serializeJson(doc, buf, sizeof(buf));
            cl->text(buf);
        }
    });
    _server.addHandler(&_ws);

    _server.begin();
    Serial.println("[WebServer] started on port 80");
}

void begin() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true); // Auto-reconnect managed by ESP-IDF

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
            _connected = true;
            Serial.printf("\n[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());
            configTime(g_cfg.tzOffsetH * 3600 + g_cfg.tzOffsetM * 60, 0, g_cfg.ntpServer);
        } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            _connected = false;
            Serial.println("\n[WiFi] Disconnected from AP");
        }
    });

    if (g_cfg.ssid[0]) {
        Serial.printf("[WiFi] connecting to %s...\n", g_cfg.ssid);
        WiFi.begin(g_cfg.ssid, g_cfg.password);
        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
            delay(200);
            Serial.print(".");
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        _connected = true;
        Serial.printf("\n[WiFi] connected! IP: %s\n", WiFi.localIP().toString().c_str());
        configTime(g_cfg.tzOffsetH * 3600 + g_cfg.tzOffsetM * 60, 0, g_cfg.ntpServer);
    } else {
        _connected = false;
        Serial.println("\n[WiFi] not connected — starting AP: NanoDeck-Setup");
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP("NanoDeck-Setup", "nanodeck123");
    }

    // ArduinoOTA setup
    ArduinoOTA.setHostname("nanodeck");
    ArduinoOTA.setPassword("nanodeck-ota");
    ArduinoOTA.begin();

    registerWebRoutes();
}

bool isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

int getRSSI() {
    return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
}

String getLocalIP() {
    return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("0.0.0.0");
}

void fetchAll() {
    if (!g_cfg.serverEnabled || !g_cfg.serverIP[0]) {
        if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
            g_sysstat.available = false;
            g_media.available   = false;
            xSemaphoreGive(g_netMtx);
        }
        return;
    }

    HTTPClient http;
    http.setTimeout(400);
    http.setReuse(false);

    // 1. /api/sysstat
    char url[128];
    snprintf(url, sizeof(url), "http://%s:%d/api/sysstat", g_cfg.serverIP, g_cfg.serverPort);
    if (http.begin(url)) {
        int code = http.GET();
        if (code == 200) {
            JsonDocument doc;
            if (!deserializeJson(doc, http.getString())) {
                if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
                    g_sysstat.cpuPercent  = doc["cpu"] | 0.0f;
                    g_sysstat.ramPercent  = doc["ram"] | 0.0f;
                    g_sysstat.diskPercent = doc["disk"] | 0.0f;
                    g_sysstat.netRxKbps   = doc["rxKbps"] | 0.0f;
                    g_sysstat.netTxKbps   = doc["txKbps"] | 0.0f;
                    g_sysstat.available   = true;
                    g_sysstat.updatedAt   = millis();
                    xSemaphoreGive(g_netMtx);
                }
            }
        } else {
            if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
                g_sysstat.available = false;
                xSemaphoreGive(g_netMtx);
            }
        }
        http.end();
    }

    // 2. /api/media
    snprintf(url, sizeof(url), "http://%s:%d/api/media", g_cfg.serverIP, g_cfg.serverPort);
    if (http.begin(url)) {
        int code = http.GET();
        if (code == 200) {
            JsonDocument doc;
            if (!deserializeJson(doc, http.getString())) {
                if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
                    strlcpy(g_media.title, doc["title"] | "—", sizeof(g_media.title));
                    strlcpy(g_media.artist, doc["artist"] | "", sizeof(g_media.artist));
                    g_media.playing   = doc["playing"] | false;
                    g_media.position  = doc["position"] | 0;
                    g_media.duration  = doc["duration"] | 0;
                    g_media.available = true;
                    g_media.updatedAt = millis();
                    xSemaphoreGive(g_netMtx);
                }
            }
        } else {
            if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
                g_media.available = false;
                xSemaphoreGive(g_netMtx);
            }
        }
        http.end();
    }

    // 3. /api/ping
    snprintf(url, sizeof(url), "http://%s:%d/api/ping", g_cfg.serverIP, g_cfg.serverPort);
    if (http.begin(url)) {
        int code = http.GET();
        if (code == 200) {
            JsonDocument doc;
            if (!deserializeJson(doc, http.getString())) {
                if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
                    g_net.pingLocal = doc["pingLocal"] | -1;
                    g_net.pingNet   = doc["pingNet"] | -1;
                    g_net.rssi      = WiFi.RSSI();
                    g_net.updatedAt = millis();
                    xSemaphoreGive(g_netMtx);
                }
            }
        }
        http.end();
    }
}

static uint32_t _lastWsPush = 0;
static uint32_t _lastWifiCheck = 0;

void loop() {
    ArduinoOTA.handle();
    _ws.cleanupClients();

    uint32_t now = millis();

    // 1. WiFi Auto-Reconnect Watchdog (every 15s if disconnected)
    if (now - _lastWifiCheck >= 15000) {
        _lastWifiCheck = now;
        if (WiFi.status() != WL_CONNECTED && g_cfg.ssid[0]) {
            Serial.println("[WiFi] Watchdog: Reconnecting WiFi...");
            WiFi.begin(g_cfg.ssid, g_cfg.password);
        }
    }

    // 2. Push live data over WebSocket every 2s
    if (now - _lastWsPush >= 2000) {
        _lastWsPush = now;
        if (_ws.count() > 0) {
            JsonDocument doc;
            
            if (xSemaphoreTake(g_sensorMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["temp"]      = g_sensor.temperature;
                doc["humidity"]  = g_sensor.humidity;
                doc["pressure"]  = g_sensor.pressure;
                doc["zambretti"] = SensorManager::getForecastLabel(g_sensor.zambretti);
                doc["trend"]     = g_sensor.trend;
                xSemaphoreGive(g_sensorMtx);
            }
            
            if (xSemaphoreTake(g_netMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["cpu"]       = g_sysstat.cpuPercent;
                doc["ram"]       = g_sysstat.ramPercent;
                doc["disk"]      = g_sysstat.diskPercent;
                xSemaphoreGive(g_netMtx);
            }
            
            if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                doc["theme"]     = (uint8_t)g_cfg.theme;
                xSemaphoreGive(g_cfgMtx);
            }
            
            char buf[512];
            serializeJson(doc, buf, sizeof(buf));
            _ws.textAll(buf);
        }
    }
}

} // namespace NetworkManager
