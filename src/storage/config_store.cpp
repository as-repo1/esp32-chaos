#include "config_store.h"
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include "../../include/config.h"

namespace ConfigStore {

void load(AppConfig& cfg) {
    File f = SPIFFS.open(CFG_FILE, "r");
    if (!f) { Serial.println("[Config] no config file, using defaults"); return; }

    JsonDocument doc;
    auto err = deserializeJson(doc, f);
    f.close();
    if (err) { Serial.println("[Config] parse error, using defaults"); return; }

    strlcpy(cfg.ssid,      doc["ssid"]     | "", sizeof cfg.ssid);
    strlcpy(cfg.password,  doc["password"] | "", sizeof cfg.password);
    strlcpy(cfg.serverIP,  doc["serverIP"] | "192.168.1.12", sizeof cfg.serverIP);
    cfg.serverPort = doc["serverPort"] | 8080;
    cfg.theme      = (ThemeId)(int)(doc["theme"] | 0);
    cfg.brightness = doc["brightness"] | 200;
    cfg.tzOffsetH  = doc["tzH"] | 5;
    cfg.tzOffsetM  = doc["tzM"] | 30;
    cfg.pomWorkMin  = doc["pomWork"]  | 25;
    cfg.pomBreakMin = doc["pomBreak"] | 5;

    // Tasks
    JsonArray tasks = doc["tasks"].as<JsonArray>();
    cfg.taskCount = 0;
    for (auto t : tasks) {
        if (cfg.taskCount >= 10) break;
        strlcpy(cfg.tasks[cfg.taskCount], t["text"] | "", 64);
        cfg.taskDone[cfg.taskCount] = t["done"] | false;
        cfg.taskCount++;
    }

    // Macros
    JsonArray macros = doc["macros"].as<JsonArray>();
    int mi = 0;
    for (auto m : macros) {
        if (mi >= 6) break;
        strlcpy(cfg.macros[mi].name,     m["name"]     | "", 24);
        strlcpy(cfg.macros[mi].icon,     m["icon"]     | "?", 8);
        strlcpy(cfg.macros[mi].endpoint, m["endpoint"] | "", 96);
        cfg.macros[mi].active = m["active"] | false;
        mi++;
    }

    // Alarm
    cfg.alarm.hour    = doc["alarm"]["hour"]    | 7;
    cfg.alarm.minute  = doc["alarm"]["minute"]  | 0;
    cfg.alarm.enabled = doc["alarm"]["enabled"] | false;

    Serial.println("[Config] loaded OK");
}

void save(const AppConfig& cfg) {
    JsonDocument doc;
    doc["ssid"]       = cfg.ssid;
    doc["password"]   = cfg.password;
    doc["serverIP"]   = cfg.serverIP;
    doc["serverPort"] = cfg.serverPort;
    doc["theme"]      = (int)cfg.theme;
    doc["brightness"] = cfg.brightness;
    doc["tzH"]        = cfg.tzOffsetH;
    doc["tzM"]        = cfg.tzOffsetM;
    doc["pomWork"]    = cfg.pomWorkMin;
    doc["pomBreak"]   = cfg.pomBreakMin;

    JsonArray tasks = doc["tasks"].to<JsonArray>();
    for (int i = 0; i < cfg.taskCount; i++) {
        auto t = tasks.add<JsonObject>();
        t["text"] = cfg.tasks[i];
        t["done"] = cfg.taskDone[i];
    }

    JsonArray macros = doc["macros"].to<JsonArray>();
    for (int i = 0; i < 6; i++) {
        auto m = macros.add<JsonObject>();
        m["name"]     = cfg.macros[i].name;
        m["icon"]     = cfg.macros[i].icon;
        m["endpoint"] = cfg.macros[i].endpoint;
        m["active"]   = cfg.macros[i].active;
    }

    auto alarm = doc["alarm"].to<JsonObject>();
    alarm["hour"]    = cfg.alarm.hour;
    alarm["minute"]  = cfg.alarm.minute;
    alarm["enabled"] = cfg.alarm.enabled;

    File f = SPIFFS.open(CFG_FILE, "w");
    if (!f) { Serial.println("[Config] save failed"); return; }
    serializeJson(doc, f);
    f.close();
    Serial.println("[Config] saved");
}

} // namespace ConfigStore
