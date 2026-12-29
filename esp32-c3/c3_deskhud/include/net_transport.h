#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include "state.h"
#include "storage_cfg.h"
#include "input_manager.h"

void triggerOsd(const String& msg, unsigned long durationMs);

namespace NetTransport {

static WiFiUDP udp;
static WebServer web(80);
static bool apMode = false;
static bool mdnsStarted = false;
static unsigned long wifiStartMs = 0;
static String serialLineBuf;
static char udpRxBuf[1024];

inline void pushNotification(uint32_t id, const String& app, const String& title, const String& body, const String& ts) {
  // Shift right to keep newest at index 0
  for (int i = (int)MAX_NOTIFS - 1; i > 0; i--) {
    hudState.notifs[i] = hudState.notifs[i - 1];
  }
  hudState.notifs[0].id = id;
  hudState.notifs[0].app = app.length() ? app : "System";
  hudState.notifs[0].title = title;
  hudState.notifs[0].body = body;
  hudState.notifs[0].ts = ts.length() ? ts : sysTel.clockStr;
  hudState.notifs[0].unread = true;

  if (hudState.notifCount < MAX_NOTIFS) hudState.notifCount++;
  hudState.notifCursor = 0;

  hudState.unreadCount = 0;
  for (uint8_t i = 0; i < hudState.notifCount; i++) {
    if (hudState.notifs[i].unread) hudState.unreadCount++;
  }

  // Trigger slide-down toast overlay
  hudState.toastItem = hudState.notifs[0];
  hudState.toastActive = true;
  hudState.toastUntilMs = millis() + TOAST_DURATION_MS;
}

inline void handleJsonPacket(const char* raw, bool fromUdp) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, raw);
  if (err) return;

  hudState.lastPcRxMs = millis();
  if (fromUdp) hudState.udpActive = true;
  else hudState.serialActive = true;

  const char* t = doc["t"] | "";
  if (strcmp(t, "a") == 0) {
    // Audio spectrum frame: {"t":"a","b":[...16 ints...],"e":42}
    JsonArray arr = doc["b"].as<JsonArray>();
    uint8_t idx = 0;
    for (JsonVariant v : arr) {
      if (idx >= SPEC_BANDS) break;
      mediaState.bands[idx++] = constrain(v.as<int>(), 0, 100);
    }
    mediaState.energy = constrain(doc["e"] | 0, 0, 100);
    mediaState.lastSpectrumMs = millis();
  } else if (strcmp(t, "s") == 0) {
    // System telemetry frame
    sysTel.cpuPct     = constrain(doc["cpu"] | (int)sysTel.cpuPct, 0, 100);
    sysTel.cpuTemp    = constrain(doc["cpu_t"] | (int)sysTel.cpuTemp, 0, 120);
    sysTel.ramPct     = constrain(doc["ram"] | (int)sysTel.ramPct, 0, 100);
    sysTel.ramUsedGb  = doc["ram_u"] | sysTel.ramUsedGb;
    sysTel.ramTotalGb = doc["ram_t"] | sysTel.ramTotalGb;

    sysTel.gpuPct     = constrain(doc["gpu"] | (int)sysTel.gpuPct, 0, 100);
    sysTel.gpuTemp    = constrain(doc["gpu_t"] | (int)sysTel.gpuTemp, 0, 120);
    sysTel.vramPct    = constrain(doc["vram"] | (int)sysTel.vramPct, 0, 100);
    if (doc["gpu_n"].is<const char*>()) sysTel.gpuName = doc["gpu_n"].as<const char*>();

    sysTel.rootPct     = constrain(doc["d_root"] | (int)sysTel.rootPct, 0, 100);
    sysTel.rootFreeGb  = doc["d_root_f"] | sysTel.rootFreeGb;
    sysTel.rootTotalGb = doc["d_root_t"] | sysTel.rootTotalGb;
    sysTel.homePct     = constrain(doc["d_home"] | (int)sysTel.homePct, 0, 100);
    sysTel.homeFreeGb  = doc["d_home_f"] | sysTel.homeFreeGb;
    sysTel.homeTotalGb = doc["d_home_t"] | sysTel.homeTotalGb;

    sysTel.rxKbps = doc["rx"] | sysTel.rxKbps;
    sysTel.txKbps = doc["tx"] | sysTel.txKbps;
    if (doc["ip"].is<const char*>()) sysTel.pcIp = doc["ip"].as<const char*>();
    if (doc["ssid"].is<const char*>()) sysTel.wifiSsid = doc["ssid"].as<const char*>();
    sysTel.vpnActive = (doc["vpn"] | 0) != 0;
    sysTel.pingMs    = doc["ping"] | sysTel.pingMs;

    if (doc["top"].is<JsonArray>()) {
      JsonArray top = doc["top"].as<JsonArray>();
      uint8_t i = 0;
      for (JsonVariant v : top) {
        if (i >= 3) break;
        sysTel.topProcs[i++] = v.as<String>();
      }
    }

    if (doc["clk"].is<const char*>())  sysTel.clockStr = doc["clk"].as<const char*>();
    if (doc["sec"].is<const char*>())  sysTel.secStr   = doc["sec"].as<const char*>();
    if (doc["date"].is<const char*>()) sysTel.dateStr  = doc["date"].as<const char*>();
    if (doc["w_t"].is<int>()) {
      sysTel.weatherTemp = doc["w_t"].as<int>();
      sysTel.weatherCode = doc["w_c"] | 0;
      sysTel.hasWeather  = true;
    }
    if (doc["ev"].is<const char*>()) sysTel.nextEvent = doc["ev"].as<const char*>();

    // Update sparklines
    uint8_t idx = sysTel.histIdx;
    sysTel.cpuHist[idx] = sysTel.cpuPct;
    // Log-scale network speed onto 0..100 for readable sparklines (10 KB/s -> ~25, 10 MB/s -> ~100)
    auto netScale = [](float kbps) -> uint8_t {
      if (kbps <= 0.5f) return 0;
      float s = log10f(kbps + 1.0f) * 24.0f;
      return (uint8_t)constrain((int)s, 1, 100);
    };
    sysTel.rxHist[idx] = netScale(sysTel.rxKbps);
    sysTel.txHist[idx] = netScale(sysTel.txKbps);
    sysTel.histIdx = (idx + 1) % SPARK_LEN;
    sysTel.lastUpdateMs = millis();

  } else if (strcmp(t, "m") == 0) {
    // Media metadata frame
    mediaState.status = doc["st"] | 0;
    if (doc["title"].is<const char*>())  mediaState.title  = doc["title"].as<const char*>();
    if (doc["artist"].is<const char*>()) mediaState.artist = doc["artist"].as<const char*>();
    mediaState.posSec   = doc["pos"] | 0;
    mediaState.durSec   = doc["dur"] | 0;
    mediaState.volume   = constrain(doc["vol"] | (int)mediaState.volume, 0, 100);
    mediaState.micMuted = (doc["mute"] | 0) != 0;

  } else if (strcmp(t, "n") == 0) {
    // Notification push
    uint32_t id   = doc["id"] | (uint32_t)millis();
    String app    = doc["app"] | "Linux";
    String title  = doc["title"] | "Notification";
    String body   = doc["body"] | "";
    String ts     = doc["ts"] | sysTel.clockStr;
    pushNotification(id, app, title, body, ts);
  } else if (strcmp(t, "cfg") == 0) {
    // Remote command to change saver/page
    if (doc["saver"].is<int>()) {
      int s = doc["saver"].as<int>();
      if (s >= 0 && s < SAVER_COUNT) {
        hudState.saverMode = (SaverMode)s;
        hudState.inScreensaver = true;
      }
    }
    if (doc["page"].is<int>()) {
      int p = doc["page"].as<int>();
      if (p >= 0 && p < PAGE_COUNT) {
        hudState.inScreensaver = false;
        InputMgr::switchPage((HudPage)p, +1);
      }
    }
  }
}

inline void handleSerialCli(String line) {
  line.trim();
  if (!line.length()) return;
  if (line.startsWith("{")) {
    handleJsonPacket(line.c_str(), false);
    return;
  }

  if (line.startsWith("WIFI ")) {
    // Format: WIFI <ssid> <pass>
    String rest = line.substring(5);
    int sp = rest.indexOf(' ');
    String ssid = (sp > 0) ? rest.substring(0, sp) : rest;
    String pass = (sp > 0) ? rest.substring(sp + 1) : "";
    ssid.trim();
    pass.trim();
    StorageCfg::saveWifi(ssid, pass);
    Serial.printf("{\"ok\":\"wifi_saved\",\"ssid\":\"%s\"}\n", ssid.c_str());
    delay(200);
    ESP.restart();
  } else if (line.startsWith("PIN ")) {
    // Format: PIN <sda> <scl> <touch> <btn> [sh1106:0|1]
    int sda = hwCfg.sdaPin, scl = hwCfg.sclPin, t = hwCfg.touchPin, b = hwCfg.btnPin, sh = hwCfg.isSh1106 ? 1 : 0;
    int parsed = sscanf(line.c_str() + 4, "%d %d %d %d %d", &sda, &scl, &t, &b, &sh);
    if (parsed >= 4) {
      hwCfg.sdaPin = sda;
      hwCfg.sclPin = scl;
      hwCfg.touchPin = t;
      hwCfg.btnPin = b;
      if (parsed >= 5) hwCfg.isSh1106 = (sh != 0);
      StorageCfg::saveHardware();
      Serial.println("{\"ok\":\"pins_saved_restarting\"}");
      delay(200);
      ESP.restart();
    } else {
      Serial.println("{\"err\":\"usage: PIN <sda> <scl> <touch> <btn> [0|1]\"}");
    }
  } else if (line.startsWith("SAVER ")) {
    int m = line.substring(6).toInt();
    if (m >= 0 && m < SAVER_COUNT) {
      hudState.saverMode = (SaverMode)m;
      hudState.inScreensaver = true;
      StorageCfg::saveUiPrefs();
      Serial.printf("{\"ok\":\"saver\",\"mode\":%d}\n", m);
    }
  } else if (line == "STATUS") {
    Serial.printf("{\"ip\":\"%s\",\"oled\":%s,\"addr\":\"0x%02X\",\"sda\":%d,\"scl\":%d,\"touch\":%d,\"btn\":%d,\"sh1106\":%d,\"page\":%d,\"saver\":%d}\n",
                  WiFi.localIP().toString().c_str(), hudState.oledOk ? "true" : "false", hudState.oledAddr,
                  hwCfg.sdaPin, hwCfg.sclPin,
                  hwCfg.touchPin, hwCfg.btnPin, hwCfg.isSh1106 ? 1 : 0,
                  (int)hudState.currentPage, (int)hudState.saverMode);
  } else if (line == "SCAN") {
    uint8_t addr = 0;
    bool ok = StorageCfg::initDisplay();
    Serial.printf("{\"scan_oled\":%s,\"sda\":%d,\"scl\":%d}\n", ok ? "true" : "false", hwCfg.sdaPin, hwCfg.sclPin);
  } else if (line == "HELP") {
    Serial.println("{\"cmds\":[\"WIFI <ssid> <pass>\",\"PIN <sda> <scl> <touch> <btn> [sh1106]\",\"SAVER <0..5>\",\"STATUS\",\"SCAN\"]}");
  }
}

inline void setupWebRoutes() {
  web.on("/", HTTP_GET, []() {
    String html = F(
      "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>DeskHUD C3</title><style>"
      "body{font-family:system-ui,sans-serif;background:#0d1117;color:#e6edf3;max-width:460px;margin:24px auto;padding:0 16px}"
      "h2{color:#58a6ff;margin-bottom:4px}p{color:#8b949e;font-size:13px}"
      ".card{background:#161b22;border:1px solid #30363d;border-radius:12px;padding:16px;margin:14px 0}"
      "label{display:block;font-size:12px;color:#8b949e;margin-top:10px}"
      "input,select{width:100%;box-sizing:border-box;padding:8px 10px;margin-top:4px;border-radius:8px;border:1px solid #30363d;background:#0d1117;color:#e6edf3}"
      "button{width:100%;margin-top:14px;padding:10px;border:0;border-radius:8px;background:#238636;color:#fff;font-weight:600;cursor:pointer}"
      ".row{display:grid;grid-template-columns:1fr 1fr;gap:10px}"
      "</style></head><body><h2>DeskHUD C3</h2><p>ESP32-C3 Mini PC Companion Setup</p>"
      "<form class='card' method='POST' action='/save'>"
      "<label>Wi-Fi SSID</label><input name='ssid' value='"
    );
    html += hwCfg.wifiSsid;
    html += F("'><label>Wi-Fi Password</label><input name='pass' type='password' value='");
    html += hwCfg.wifiPass;
    html += F("'><div class='row'><div><label>OLED SDA GPIO</label><input name='sda' type='number' value='");
    html += String(hwCfg.sdaPin);
    html += F("'></div><div><label>OLED SCL GPIO</label><input name='scl' type='number' value='");
    html += String(hwCfg.sclPin);
    html += F("'></div></div><div class='row'><div><label>Touch GPIO</label><input name='touch' type='number' value='");
    html += String(hwCfg.touchPin);
    html += F("'></div><div><label>Button GPIO</label><input name='btn' type='number' value='");
    html += String(hwCfg.btnPin);
    html += F("'></div></div><div class='row'><div><label>OLED Driver</label><select name='sh1106'>");
    html += String(hwCfg.isSh1106 ? "<option value='0'>SSD1306 (0.96)</option><option value='1' selected>SH1106 (1.3)</option>"
                                  : "<option value='0' selected>SSD1306 (0.96)</option><option value='1'>SH1106 (1.3)</option>");
    html += F("</select></div><div><label>Idle Saver (sec, 0=off)</label><input name='idle' type='number' value='");
    html += String(hwCfg.idleSaverSec);
    html += F("'></div></div><label>OLED Brightness (10-255)</label><input name='contrast' type='number' min='10' max='255' value='");
    html += String(hwCfg.contrast);
    html += F("'><button type='submit'>Save & Reboot</button></form></body></html>");
    web.send(200, "text/html", html);
  });

  web.on("/save", HTTP_POST, []() {
    if (web.hasArg("ssid") && web.arg("ssid").length() > 0) {
      StorageCfg::saveWifi(web.arg("ssid"), web.arg("pass"));
    }
    if (web.hasArg("sda")) hwCfg.sdaPin = web.arg("sda").toInt();
    if (web.hasArg("scl")) hwCfg.sclPin = web.arg("scl").toInt();
    if (web.hasArg("touch")) hwCfg.touchPin = web.arg("touch").toInt();
    if (web.hasArg("btn")) hwCfg.btnPin = web.arg("btn").toInt();
    if (web.hasArg("sh1106")) hwCfg.isSh1106 = (web.arg("sh1106").toInt() != 0);
    if (web.hasArg("idle")) hwCfg.idleSaverSec = constrain(web.arg("idle").toInt(), 0, 3600);
    if (web.hasArg("contrast")) hwCfg.contrast = constrain(web.arg("contrast").toInt(), 10, 255);
    StorageCfg::saveHardware();
    web.send(200, "text/html", "<html><body style='background:#0d1117;color:#e6edf3;font-family:sans-serif;padding:24px'><h3>Saved! Rebooting DeskHUD C3...</h3></body></html>");
    delay(400);
    ESP.restart();
  });

  web.begin();
}

inline void setup() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_HOSTNAME);
  if (hwCfg.wifiSsid.length() > 0) {
    WiFi.begin(hwCfg.wifiSsid.c_str(), hwCfg.wifiPass.c_str());
    wifiStartMs = millis();
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID);
    apMode = true;
  }
  udp.begin(UDP_LISTEN_PORT);
  setupWebRoutes();
}

inline void loop() {
  // Handle Wi-Fi STA -> AP fallback if SSID cannot connect in 12s
  if (!apMode && hwCfg.wifiSsid.length() > 0) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!hudState.wifiConnected) {
        hudState.wifiConnected = true;
        if (!mdnsStarted && MDNS.begin(MDNS_HOSTNAME)) {
          MDNS.addService("deskhud", "udp", UDP_LISTEN_PORT);
          MDNS.addService("http", "tcp", 80);
          mdnsStarted = true;
        }
      }
    } else {
      hudState.wifiConnected = false;
      if (millis() - wifiStartMs > 12000 && WiFi.getMode() != WIFI_AP_STA) {
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(AP_SSID);
        apMode = true;
      }
    }
  }

  web.handleClient();

  // Read UDP packets
  int pktSize = udp.parsePacket();
  while (pktSize > 0) {
    int len = udp.read(udpRxBuf, sizeof(udpRxBuf) - 1);
    if (len > 0) {
      udpRxBuf[len] = '\0';
      hudState.pcUdpIp = udp.remoteIP();
      hudState.pcUdpPort = udp.remotePort();
      handleJsonPacket(udpRxBuf, true);
    }
    pktSize = udp.parsePacket();
  }

  // Read USB Serial lines
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      handleSerialCli(serialLineBuf);
      serialLineBuf = "";
    } else if (c != '\r' && serialLineBuf.length() < 900) {
      serialLineBuf += c;
    }
  }
}

inline void sendActionJson(const String& jsonLine) {
  Serial.println(jsonLine);
  if (hudState.wifiConnected && hudState.pcUdpPort > 0) {
    udp.beginPacket(hudState.pcUdpIp, hudState.pcUdpPort);
    udp.print(jsonLine);
    udp.print('\n');
    udp.endPacket();
  }
}

} // namespace NetTransport
