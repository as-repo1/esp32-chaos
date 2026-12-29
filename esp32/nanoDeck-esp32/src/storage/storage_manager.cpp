#include "storage_manager.h"
#include <SPIFFS.h>
#include <ArduinoJson.h>

namespace StorageManager {

bool begin() {
    if (!SPIFFS.begin(true)) {
        Serial.println("[SPIFFS] mount failed, formatting...");
        if (SPIFFS.format() && SPIFFS.begin(true)) {
            Serial.println("[SPIFFS] formatted successfully");
            return true;
        }
        Serial.println("[SPIFFS] format/mount error");
        return false;
    }
    return true;
}

bool loadConfig(AppConfig& cfg) {
    if (!SPIFFS.exists(CFG_FILE)) {
        Serial.println("[Config] no config file found, keeping defaults");
        return false;
    }
    File f = SPIFFS.open(CFG_FILE, "r");
    if (!f) return false;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[Config] JSON parse error: %s\n", err.c_str());
        return false;
    }

    if (doc["ssid"].is<const char*>()) strlcpy(cfg.ssid, doc["ssid"], sizeof(cfg.ssid));
    if (doc["password"].is<const char*>()) strlcpy(cfg.password, doc["password"], sizeof(cfg.password));
    if (doc["serverIP"].is<const char*>()) strlcpy(cfg.serverIP, doc["serverIP"], sizeof(cfg.serverIP));
    if (doc["serverPort"].is<uint16_t>()) cfg.serverPort = doc["serverPort"];
    if (doc["serverEnabled"].is<bool>()) cfg.serverEnabled = doc["serverEnabled"];
    if (doc["theme"].is<uint8_t>()) cfg.theme = (ThemeId)(uint8_t)doc["theme"];
    if (doc["brightness"].is<uint8_t>()) cfg.brightness = doc["brightness"];
    if (doc["iconStyle"].is<uint8_t>()) cfg.iconStyle = (IconStyle)(uint8_t)doc["iconStyle"];
    if (doc["oledMode"].is<uint8_t>()) cfg.oledMode = (OledMode)(uint8_t)doc["oledMode"];
    if (doc["tempUnitF"].is<bool>()) cfg.tempUnitF = doc["tempUnitF"];
    if (doc["autoDimSec"].is<uint16_t>()) cfg.autoDimSec = doc["autoDimSec"];
    if (doc["clock12h"].is<bool>()) cfg.clock12h = doc["clock12h"];
    if (doc["pomPreset"].is<uint8_t>()) cfg.pomPreset = doc["pomPreset"];
    if (doc["pomWork"].is<uint16_t>()) cfg.pomWorkMin = doc["pomWork"];
    if (doc["pomBreak"].is<uint16_t>()) cfg.pomBreakMin = doc["pomBreak"];
    if (doc["appVisibleMask"].is<uint16_t>()) cfg.appVisibleMask = doc["appVisibleMask"];

    if (doc["tasks"].is<JsonArray>()) {
        cfg.taskCount = 0;
        for (JsonObject t : doc["tasks"].as<JsonArray>()) {
            if (cfg.taskCount >= 10) break;
            const char* txt = t["text"] | "";
            strlcpy(cfg.tasks[cfg.taskCount], txt, sizeof(cfg.tasks[0]));
            cfg.taskDone[cfg.taskCount] = t["done"] | false;
            cfg.taskCount++;
        }
    }

    if (doc["macros"].is<JsonArray>()) {
        uint8_t i = 0;
        for (JsonObject m : doc["macros"].as<JsonArray>()) {
            if (i >= 6) break;
            strlcpy(cfg.macros[i].name, m["name"] | "", sizeof(cfg.macros[0].name));
            strlcpy(cfg.macros[i].icon, m["icon"] | "?", sizeof(cfg.macros[0].icon));
            strlcpy(cfg.macros[i].endpoint, m["endpoint"] | "", sizeof(cfg.macros[0].endpoint));
            cfg.macros[i].active = m["active"] | false;
            i++;
        }
    }

    if (doc["alarm"].is<JsonObject>()) {
        cfg.alarm.hour = doc["alarm"]["hour"] | 7;
        cfg.alarm.minute = doc["alarm"]["minute"] | 0;
        cfg.alarm.enabled = doc["alarm"]["enabled"] | false;
    }

    Serial.println("[Config] loaded from SPIFFS");
    return true;
}

bool saveConfig(const AppConfig& cfg) {
    File f = SPIFFS.open(CFG_FILE, "w");
    if (!f) return false;

    JsonDocument doc;
    doc["ssid"] = cfg.ssid;
    doc["password"] = cfg.password;
    doc["serverIP"] = cfg.serverIP;
    doc["serverPort"] = cfg.serverPort;
    doc["serverEnabled"] = cfg.serverEnabled;
    doc["theme"] = (uint8_t)cfg.theme;
    doc["brightness"] = cfg.brightness;
    doc["iconStyle"] = (uint8_t)cfg.iconStyle;
    doc["oledMode"] = (uint8_t)cfg.oledMode;
    doc["tempUnitF"] = cfg.tempUnitF;
    doc["autoDimSec"] = cfg.autoDimSec;
    doc["clock12h"] = cfg.clock12h;
    doc["pomPreset"] = cfg.pomPreset;
    doc["pomWork"] = cfg.pomWorkMin;
    doc["pomBreak"] = cfg.pomBreakMin;
    doc["appVisibleMask"] = cfg.appVisibleMask;

    JsonArray tArr = doc["tasks"].to<JsonArray>();
    for (uint8_t i = 0; i < cfg.taskCount; i++) {
        JsonObject t = tArr.add<JsonObject>();
        t["text"] = cfg.tasks[i];
        t["done"] = cfg.taskDone[i];
    }

    JsonArray mArr = doc["macros"].to<JsonArray>();
    for (uint8_t i = 0; i < 6; i++) {
        JsonObject m = mArr.add<JsonObject>();
        m["name"] = cfg.macros[i].name;
        m["icon"] = cfg.macros[i].icon;
        m["endpoint"] = cfg.macros[i].endpoint;
        m["active"] = cfg.macros[i].active;
    }

    JsonObject a = doc["alarm"].to<JsonObject>();
    a["hour"] = cfg.alarm.hour;
    a["minute"] = cfg.alarm.minute;
    a["enabled"] = cfg.alarm.enabled;

    serializeJson(doc, f);
    f.close();
    Serial.println("[Config] saved to SPIFFS");
    return true;
}

} // namespace StorageManager
