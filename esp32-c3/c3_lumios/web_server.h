#pragma once
#include "config.h"

// ====================================================================
// WEB SERVER & WEBSOCKET ENGINE (REST API & REAL-TIME STREAMING)
// ====================================================================

static inline int findJsonVal(const String& body, const String& key) {
  int k = body.indexOf("\"" + key + "\"");
  if (k < 0) return -1;
  int colon = body.indexOf(':', k);
  if (colon < 0) return -1;
  int valStart = colon + 1;
  while (valStart < (int)body.length() && (body[valStart] == ' ' || body[valStart] == '\t')) valStart++;
  return valStart;
}

static inline String escapeJson(const String& s) {
  String out = "";
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\r') out += "\\r";
    else if (c == '\n') out += "\\n";
    else if (c == '\t') out += "\\t";
    else out += c;
  }
  return out;
}

inline void handleRoot() {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html", (const char*)chaos_html_gz, chaos_html_gz_len);
}

inline void parseSegI(const char* str, size_t len) {
  if (!str || len == 0) return;
  isLiveStreaming = true;
  lastStreamPacketTime = millis();
  powerOn = true;

  int currentIdx = 0;
  size_t p = 0;
  while (p < len) {
    while (p < len && (str[p] == ' ' || str[p] == ',' || str[p] == '\t' || str[p] == '\r' || str[p] == '\n')) p++;
    if (p >= len) break;

    if (str[p] == '[') {
      p++;
      int r = atoi(str + p);
      while (p < len && str[p] != ',') p++;
      if (p < len) p++;
      int g = atoi(str + p);
      while (p < len && str[p] != ',') p++;
      if (p < len) p++;
      int b = atoi(str + p);
      while (p < len && str[p] != ']') p++;
      if (p < len) p++;

      if (currentIdx >= 0 && currentIdx < NUM_LEDS) {
        uint8_t cr = (uint16_t(r) * calibR) / 255;
        uint8_t cg = (uint16_t(g) * calibG) / 255;
        uint8_t cb = (uint16_t(b) * calibB) / 255;
        strip.setPixelColor(currentIdx, cr, cg, cb);
      }
      currentIdx++;
    } else if (isdigit(str[p]) || str[p] == '-') {
      int num1 = atoi(str + p);
      while (p < len && (isdigit(str[p]) || str[p] == '-')) p++;
      while (p < len && (str[p] == ' ' || str[p] == ',')) p++;
      if (p < len && (isdigit(str[p]) || str[p] == '-')) {
        int num2 = atoi(str + p);
        while (p < len && (isdigit(str[p]) || str[p] == '-')) p++;
        while (p < len && (str[p] == ' ' || str[p] == ',')) p++;
        if (p < len && str[p] == '[') {
          p++;
          int r = atoi(str + p);
          while (p < len && str[p] != ',') p++;
          if (p < len) p++;
          int g = atoi(str + p);
          while (p < len && str[p] != ',') p++;
          if (p < len) p++;
          int b = atoi(str + p);
          while (p < len && str[p] != ']') p++;
          if (p < len) p++;

          int start = constrain(num1, 0, NUM_LEDS);
          int stop = constrain(num2, 0, NUM_LEDS);
          uint8_t cr = (uint16_t(r) * calibR) / 255;
          uint8_t cg = (uint16_t(g) * calibG) / 255;
          uint8_t cb = (uint16_t(b) * calibB) / 255;
          for (int i = start; i < stop; i++) {
            strip.setPixelColor(i, cr, cg, cb);
          }
          currentIdx = stop;
        }
      } else {
        currentIdx = num1;
      }
    } else {
      p++;
    }
  }
  streamDirty = true;
}

inline void parseJsonState(String body) {
  int iIdx = body.indexOf("\"i\":[");
  if (iIdx < 0) iIdx = body.indexOf("\"i\": [");
  if (iIdx >= 0) {
    int openB = body.indexOf('[', iIdx);
    if (openB >= 0) {
      int bracketCount = 0;
      int closeB = -1;
      for (int i = openB; i < (int)body.length(); i++) {
        if (body[i] == '[') bracketCount++;
        else if (body[i] == ']') {
          bracketCount--;
          if (bracketCount == 0) {
            closeB = i;
            break;
          }
        }
      }
      if (closeB > openB) {
        String iContent = body.substring(openB + 1, closeB);
        parseSegI(iContent.c_str(), iContent.length());
        return;
      }
    }
  }

  int onIdx = body.indexOf("\"on\":");
  if (onIdx >= 0) {
    String onVal = body.substring(onIdx + 5);
    if (onVal.startsWith("true") || onVal.startsWith("1")) {
      powerOn = true;
      applyCurrentLighting(true);
      triggerOSD("LIGHT: ON", 1200);
    } else if (onVal.startsWith("false") || onVal.startsWith("0")) {
      powerOn = false;
      applyCurrentLighting(true);
      triggerOSD("LIGHT: OFF", 1200);
    }
  }

  int briIdx = body.indexOf("\"bri\":");
  if (briIdx >= 0) {
    brightness = constrain(body.substring(briIdx + 6).toInt(), 0, 255);
    applyCurrentLighting(true);
    triggerOSD("BRI: " + String(map(brightness, 0, 255, 0, 100)) + "%", 1000);
  }

  int fxIdx = body.indexOf("\"fx\":");
  if (fxIdx >= 0) {
    currentEffect = constrain(body.substring(fxIdx + 5).toInt(), 0, NUM_EFFECTS - 1);
    applyCurrentLighting(true);
    triggerOSD("FX: " + String(effectNames[currentEffect]), 1200);
  }

  int sxIdx = body.indexOf("\"sx\":");
  if (sxIdx >= 0) {
    int sx = constrain(body.substring(sxIdx + 5).toInt(), 0, 255);
    effectSpeed = map(sx, 0, 255, 5, 100);
  }

  int colIdx = body.indexOf("\"col\":");
  if (colIdx >= 0) {
    int openBracket = body.indexOf("[[", colIdx);
    if (openBracket >= 0) {
      int closeBracket = body.indexOf("]", openBracket + 2);
      if (closeBracket > openBracket) {
        String cStr = body.substring(openBracket + 2, closeBracket);
        int c1 = cStr.indexOf(',');
        int c2 = cStr.indexOf(',', c1 + 1);
        if (c1 > 0 && c2 > 0) {
          redVal = constrain(cStr.substring(0, c1).toInt(), 0, 255);
          greenVal = constrain(cStr.substring(c1 + 1, c2).toInt(), 0, 255);
          blueVal = constrain(cStr.substring(c2 + 1).toInt(), 0, 255);
          if (body.indexOf("\"fx\":") < 0) {
            currentEffect = 0;
          }
          applyCurrentLighting(true);
        }
      }
    }
  }
}

inline void handleJsonState() {
  String json = "{\"on\":" + String(powerOn ? "true" : "false") + ",";
  json += "\"bri\":" + String(brightness) + ",";
  json += "\"transition\":7,";
  json += "\"ps\":-1,";
  json += "\"order\":\"" + ledColorOrder + "\",";
  json += "\"calib_g\":" + String(calibG) + ",";
  json += "\"seg\":[{";
  json += "\"id\":0,";
  json += "\"start\":0,";
  json += "\"stop\":" + String(NUM_LEDS) + ",";
  json += "\"len\":" + String(NUM_LEDS) + ",";
  json += "\"col\":[[" + String(redVal) + "," + String(greenVal) + "," + String(blueVal) + "],[0,0,0],[0,0,0]],";
  json += "\"fx\":" + String(currentEffect) + ",";
  json += "\"sx\":" + String(map(effectSpeed, 5, 100, 0, 255)) + ",";
  json += "\"ix\":128,";
  json += "\"pal\":0";
  json += "}]}";
  server.send(200, "application/json", json);
}

inline void handleJsonStatePost() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    parseJsonState(body);
  }
  handleJsonState();
}

inline void handleJsonInfo() {
  String json = "{\"ver\":\"0.14.0\",\"vid\":2310130,";
  json += "\"leds\":{\"count\":" + String(NUM_LEDS) + ",\"pwr\":0,\"fps\":45,\"maxpwr\":0,\"maxseg\":1},";
  json += "\"name\":\"Chaos ESP32 Light\",";
  json += "\"udpport\":21324,";
  json += "\"live\":false,";
  json += "\"fxcount\":" + String(NUM_EFFECTS) + ",";
  json += "\"palcount\":5,";
  json += "\"arch\":\"esp32s3\",";
  json += "\"core\":\"3.3.12\",";
  json += "\"freeheap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"uptime\":" + String(millis() / 1000) + ",";
  json += "\"brand\":\"WLED\"";
  json += "}";
  server.send(200, "application/json", json);
}

inline void handleJsonEff() {
  String json = "[";
  for (int i = 0; i < NUM_EFFECTS; i++) {
    json += "\"" + String(effectNames[i]) + "\"";
    if (i < NUM_EFFECTS - 1) json += ",";
  }
  json += "]";
  server.send(200, "application/json", json);
}

inline void handleJsonPal() {
  server.send(200, "application/json", "[\"Default\",\"Neon Cyber\",\"Synthwave\",\"Matrix Emerald\",\"Solar Ember\"]");
}

inline void handlePresets() {
  server.send(200, "application/json", "{}");
}

inline void handleJsonNodes() {
  server.send(200, "application/json", "{\"nodes\":[]}");
}

inline void handleJsonCfg() {
  server.send(200, "application/json", "{}");
}

inline void handleSet() {
  if (server.hasArg("p")) {
    powerOn = (server.arg("p").toInt() == 1);
    applyCurrentLighting(true);
    triggerOSD(powerOn ? "LIGHT: ON" : "LIGHT: OFF", 1200);
  }
  if (server.hasArg("b")) {
    brightness = constrain(server.arg("b").toInt(), 0, 255);
    applyCurrentLighting(true);
    triggerOSD("BRI: " + String(map(brightness, 0, 255, 0, 100)) + "%", 1000);
  }
  if (server.hasArg("s")) {
    effectSpeed = constrain(server.arg("s").toInt(), 5, 100);
  }
  if (server.hasArg("fx")) {
    currentEffect = constrain(server.arg("fx").toInt(), 0, NUM_EFFECTS - 1);
    applyCurrentLighting(true);
    triggerOSD("FX: " + String(effectNames[currentEffect]), 1200);
  }
  if (server.hasArg("r") && server.hasArg("g") && server.hasArg("b")) {
    redVal = server.arg("r").toInt();
    greenVal = server.arg("g").toInt();
    blueVal = server.arg("b").toInt();
    currentEffect = 0;
    applyCurrentLighting(true);
    prefs.putUChar("r", redVal);
    prefs.putUChar("g", greenVal);
    prefs.putUChar("b", blueVal);
  }
  if (server.hasArg("order")) {
    setLedColorOrder(server.arg("order"), true);
  }
  if (server.hasArg("calib_g") || server.hasArg("g_scale")) {
    int gScale = server.hasArg("calib_g") ? server.arg("calib_g").toInt() : server.arg("g_scale").toInt();
    calibG = (uint8_t)constrain(gScale, 40, 255);
    applyCurrentLighting(true);
    triggerOSD("ANTI-GREEN: " + String(map(calibG, 0, 255, 0, 100)) + "%", 1200);
    prefs.putUChar("calib_g", calibG);
  }
  if (server.hasArg("calib_r")) {
    calibR = (uint8_t)constrain(server.arg("calib_r").toInt(), 40, 255);
    applyCurrentLighting(true);
    prefs.putUChar("calib_r", calibR);
  }
  if (server.hasArg("calib_b")) {
    calibB = (uint8_t)constrain(server.arg("calib_b").toInt(), 40, 255);
    applyCurrentLighting(true);
    prefs.putUChar("calib_b", calibB);
  }
  if (server.hasArg("wb")) {
    String wb = server.arg("wb");
    wb.toLowerCase();
    if (wb == "smd5050" || wb == "clean" || wb == "antigreen") {
      calibR = 255; calibG = 195; calibB = 250;
      triggerOSD("WB: ANTI-GREEN", 1200);
    } else if (wb == "warm" || wb == "candle") {
      calibR = 255; calibG = 150; calibB = 80;
      triggerOSD("WB: WARM 3000K", 1200);
    } else if (wb == "cool" || wb == "6500k") {
      calibR = 255; calibG = 255; calibB = 255;
      triggerOSD("WB: COOL 6500K", 1200);
    }
    applyCurrentLighting(true);
    prefs.putUChar("calib_g", calibG);
    prefs.putUChar("calib_r", calibR);
    prefs.putUChar("calib_b", calibB);
  }
  if (server.hasArg("oledmode")) {
    oledMode = constrain(server.arg("oledmode").toInt(), 0, 8);
  }
  if (server.hasArg("face") || server.hasArg("clockface")) {
    int f = server.hasArg("face") ? server.arg("face").toInt() : server.arg("clockface").toInt();
    clockFace = constrain(f, 0, 7);
    oledMode = OLED_MODE_CLOCK;
    prefs.putUChar("face", clockFace);
    const char* faceNames[8] = {
      "FACE: STUDIO",
      "FACE: CHRONOS",
      "FACE: BAUHAUS",
      "FACE: CYBER HUD",
      "FACE: HORIZON",
      "FACE: AVIATOR",
      "FACE: NEO-TOKYO",
      "FACE: ZEN MINIMAL"
    };
    triggerOSD(faceNames[clockFace], 1200);
  }
  if (server.hasArg("autoswitch")) {
    oledAutoSwitch = server.arg("autoswitch").toInt() != 0;
  }
  if (server.hasArg("auto")) {
    oledAutoSwitch = server.arg("auto").toInt() != 0;
  }
  if (server.hasArg("srv_led")) {
    serviceLeds = server.arg("srv_led").toInt() != 0;
    if (!serviceLeds) { strip.clear(); strip.show(); } else { applyCurrentLighting(true); }
  }
  if (server.hasArg("srv_ble")) {
    serviceBle = server.arg("srv_ble").toInt() != 0;
  }
  if (server.hasArg("srv_snd")) {
    soundFxEnabled = server.arg("srv_snd").toInt() != 0;
  }
  if (server.hasArg("os_state")) {
    osState = server.arg("os_state").toInt();
  }
  if (server.hasArg("carousel")) {
    carouselIndex = constrain(server.arg("carousel").toInt(), 0, NUM_APPS - 1);
  }
  if (server.hasArg("ble_mode")) {
    bleMode = constrain(server.arg("ble_mode").toInt(), 0, NUM_BLE_MODES - 1);
  }
  if (server.hasArg("srv_sns")) {
    serviceSensors = server.arg("srv_sns").toInt() != 0;
  }
  if (server.hasArg("srv_srv")) {
    serviceServo = server.arg("srv_srv").toInt() != 0;
  }
  if (server.hasArg("servo_deg")) {
    servoAngle = constrain(server.arg("servo_deg").toInt(), 0, 180);
    setServoAngle(servoAngle);
  }
  if (server.hasArg("servo_mode")) {
    servoMode = constrain(server.arg("servo_mode").toInt(), 0, NUM_SERVO_MODES - 1);
  }
  if (server.hasArg("gesture_on")) {
    gestureControlEnabled = server.arg("gesture_on").toInt() != 0;
  }
  if (server.hasArg("air_fader")) {
    airFaderMode = (uint8_t)constrain(server.arg("air_fader").toInt(), 0, 2);
    prefs.putUChar("air_fader", airFaderMode);
  }
  if (server.hasArg("presence_wake")) {
    presenceWakeEnabled = server.arg("presence_wake").toInt() != 0;
    prefs.putBool("pres_wake", presenceWakeEnabled);
  }
  if (server.hasArg("presence_dist")) {
    presenceDistanceCm = (uint16_t)constrain(server.arg("presence_dist").toInt(), 20, 200);
    prefs.putUShort("pres_dist", presenceDistanceCm);
  }

  // Internal Onboard RGB LED Control
  if (server.hasArg("srv_rgb")) {
    serviceRgbInternal = server.arg("srv_rgb").toInt() != 0;
    markSettingsDirty();
  }
  if (server.hasArg("rgb_mode")) {
    rgbInternalMode = (uint8_t)constrain(server.arg("rgb_mode").toInt(), 0, 7);
    markSettingsDirty();
  }
  if (server.hasArg("rgb_bri")) {
    rgbInternalBrightness = (uint8_t)constrain(server.arg("rgb_bri").toInt(), 0, 255);
    markSettingsDirty();
  }
  if (server.hasArg("rgb_r") && server.hasArg("rgb_g") && server.hasArg("rgb_b")) {
    rgbCustomR = (uint8_t)constrain(server.arg("rgb_r").toInt(), 0, 255);
    rgbCustomG = (uint8_t)constrain(server.arg("rgb_g").toInt(), 0, 255);
    rgbCustomB = (uint8_t)constrain(server.arg("rgb_b").toInt(), 0, 255);
    markSettingsDirty();
  }
  if (server.hasArg("rgb_hex")) {
    String h = server.arg("rgb_hex");
    if (h.startsWith("#")) h = h.substring(1);
    if (h.length() == 6) {
      long col = strtol(h.c_str(), NULL, 16);
      rgbCustomR = (col >> 16) & 0xFF;
      rgbCustomG = (col >> 8) & 0xFF;
      rgbCustomB = col & 0xFF;
      markSettingsDirty();
    }
  }
  if (server.hasArg("rgb_cidx")) {
    rgbCustomColorIdx = (uint8_t)constrain(server.arg("rgb_cidx").toInt(), 0, 7);
    rgbCustomR = rgbColorPresets[rgbCustomColorIdx][0];
    rgbCustomG = rgbColorPresets[rgbCustomColorIdx][1];
    rgbCustomB = rgbColorPresets[rgbCustomColorIdx][2];
    markSettingsDirty();
  }

  // Direct BLE HID Test Dispatcher
  if (server.hasArg("ble_test")) {
    String t = server.arg("ble_test");
    t.toLowerCase();
    if (t == "play" || t == "pause") sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
    else if (t == "vol_up") sendBleMediaKey(KEY_MEDIA_VOLUME_UP);
    else if (t == "vol_down") sendBleMediaKey(KEY_MEDIA_VOLUME_DOWN);
    else if (t == "next") sendBleMediaKey(KEY_MEDIA_NEXT_TRACK);
    else if (t == "prev") sendBleMediaKey(KEY_MEDIA_PREVIOUS_TRACK);
    else if (t == "mute") sendBleMediaKey(KEY_MEDIA_MUTE);
  }

  // Mini Games Remote Web Action
  if (server.hasArg("game_action")) {
    handleGameInput(server.arg("game_action").toInt());
  }
  if (server.hasArg("game_id")) {
    activeGameId = (uint8_t)constrain(server.arg("game_id").toInt(), 0, 3);
    gameState = 1;
    if (activeGameId == 0) initSnake();
    else if (activeGameId == 1) initPong();
    else if (activeGameId == 2) initInvaders();
    else if (activeGameId == 3) initFlappy();
    osState = OS_STATE_APP;
    carouselIndex = APP_GAMES;
  }

  // Dynamic GPIO Pin Customization & Remapping
  if (server.hasArg("pin_reset")) {
    resetPinConfig();
    server.send(200, "application/json", "{\"status\":\"ok\",\"reboot\":true,\"msg\":\"Factory pinout restored. Rebooting...\"}");
    delay(400);
    ESP.restart();
    return;
  }

  bool pinsChanged = false;
  if (server.hasArg("pin_led"))     { hwPins.ledPin         = (int8_t)server.arg("pin_led").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_trig"))    { hwPins.sonarTrig      = (int8_t)server.arg("pin_trig").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_echo"))    { hwPins.sonarEcho      = (int8_t)server.arg("pin_echo").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_btn_l"))   { hwPins.btnLeft        = (int8_t)server.arg("pin_btn_l").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_btn_r"))   { hwPins.btnRight       = (int8_t)server.arg("pin_btn_r").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_btn_sel")) { hwPins.btnSelect      = (int8_t)server.arg("pin_btn_sel").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_btn_ble")) { hwPins.btnBle         = (int8_t)server.arg("pin_btn_ble").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_touch"))   { hwPins.touchPin       = (int8_t)server.arg("pin_touch").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_servo"))   { hwPins.servoPin       = (int8_t)server.arg("pin_servo").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_snd"))     { hwPins.speakerPin     = (int8_t)server.arg("pin_snd").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_sda"))     { hwPins.oledSda        = (int8_t)server.arg("pin_sda").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_scl"))     { hwPins.oledScl        = (int8_t)server.arg("pin_scl").toInt(); pinsChanged = true; }
  if (server.hasArg("pin_rgb"))     { hwPins.internalRgbPin = (int8_t)server.arg("pin_rgb").toInt(); pinsChanged = true; }

  if (pinsChanged) {
    savePinConfig();
    server.send(200, "application/json", "{\"status\":\"ok\",\"reboot\":true,\"msg\":\"Custom pinout saved. Rebooting...\"}");
    delay(400);
    ESP.restart();
    return;
  }

  // Media telemetry via /set
  if (server.hasArg("media_title")) { mediaTitle = server.arg("media_title"); lastMediaUpdate = millis(); scrollOffset = 0; }
  if (server.hasArg("media_artist")) { mediaArtist = server.arg("media_artist"); lastMediaUpdate = millis(); }
  if (server.hasArg("media_app")) { mediaApp = server.arg("media_app"); }
  if (server.hasArg("media_pos")) { mediaPos = server.arg("media_pos").toInt(); }
  if (server.hasArg("media_dur")) { mediaDur = server.arg("media_dur").toInt(); }
  if (server.hasArg("media_playing")) {
    mediaPlaying = (server.arg("media_playing").toInt() == 1 || server.arg("media_playing") == "true");
    lastMediaUpdate = millis();
  }

  // IoT Connected Devices & Hardware Profiler
  bool hwChanged = false;
  if (server.hasArg("hw_led")) { hwProfile.hasLeds = (server.arg("hw_led").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_sonar")) { hwProfile.hasSonar = (server.arg("hw_sonar").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_servo")) { hwProfile.hasServo = (server.arg("hw_servo").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_snd")) { hwProfile.hasSpeaker = (server.arg("hw_snd").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_audio")) { hwProfile.hasAudioOut = (server.arg("hw_audio").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_touch")) { hwProfile.hasTouchButton = (server.arg("hw_touch").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_ble_btn")) { hwProfile.hasBleButton = (server.arg("hw_ble_btn").toInt() != 0); hwChanged = true; }
  if (server.hasArg("hw_nav_btns")) { hwProfile.numNavButtons = (uint8_t)server.arg("hw_nav_btns").toInt(); hwChanged = true; }
  if (server.hasArg("hw_led_count")) { hwProfile.ledCount = (uint16_t)server.arg("hw_led_count").toInt(); hwChanged = true; }
  if (hwChanged) applyHardwareOptimization();
  markSettingsDirty();
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

inline void handleMediaHTTP() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    auto extractJsonVal = [](const String& src, const String& key) -> String {
      int idx = src.indexOf("\"" + key + "\"");
      if (idx < 0) return "";
      int colon = src.indexOf(':', idx);
      if (colon < 0) return "";
      int start = colon + 1;
      while (start < (int)src.length() && (src[start] == ' ' || src[start] == '\t' || src[start] == '\r' || src[start] == '\n')) start++;
      if (start >= (int)src.length()) return "";
      if (src[start] == '"') {
        int end = src.indexOf('"', start + 1);
        if (end < 0) return "";
        return src.substring(start + 1, end);
      } else {
        int end = start;
        while (end < (int)src.length() && src[end] != ',' && src[end] != '}' && src[end] != ' ' && src[end] != '\r' && src[end] != '\n') end++;
        return src.substring(start, end);
      }
    };
    String t = extractJsonVal(body, "title");
    if (t.length()) mediaTitle = t;
    String a = extractJsonVal(body, "artist");
    if (a.length()) mediaArtist = a;
    String ap = extractJsonVal(body, "app");
    if (!ap.length()) ap = extractJsonVal(body, "source");
    if (ap.length()) mediaApp = ap;
    String p = extractJsonVal(body, "pos");
    if (!p.length()) p = extractJsonVal(body, "position");
    if (p.length()) mediaPos = p.toInt();
    String d = extractJsonVal(body, "dur");
    if (!d.length()) d = extractJsonVal(body, "duration");
    if (d.length()) mediaDur = d.toInt();
    String s = extractJsonVal(body, "status");
    if (!s.length()) s = extractJsonVal(body, "playing");
    if (s.length()) mediaPlaying = (s.indexOf("play") >= 0 || s == "true" || s == "1");
  }

  if (server.hasArg("app")) mediaApp = server.arg("app");
  if (server.hasArg("source")) mediaApp = server.arg("source");
  if (server.hasArg("title")) mediaTitle = server.arg("title");
  if (server.hasArg("artist")) mediaArtist = server.arg("artist");
  if (server.hasArg("pos")) mediaPos = server.arg("pos").toInt();
  if (server.hasArg("position")) mediaPos = server.arg("position").toInt();
  if (server.hasArg("dur")) mediaDur = server.arg("dur").toInt();
  if (server.hasArg("duration")) mediaDur = server.arg("duration").toInt();
  if (server.hasArg("status")) mediaPlaying = (server.arg("status").indexOf("play") >= 0 || server.arg("status") == "true" || server.arg("status") == "1");
  if (server.hasArg("playing")) mediaPlaying = (server.arg("playing") == "1" || server.arg("playing") == "true");

  lastMediaUpdate = millis();
  scrollOffset = 0;
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

inline void handleLyricsHTTP() {
  if (server.hasArg("prev")) lyricsLinePrev = server.arg("prev");
  if (server.hasArg("curr")) lyricsLineCurr = server.arg("curr");
  if (server.hasArg("next")) lyricsLineNext = server.arg("next");
  if (server.hasArg("wipe")) lyricsWipeProgress = server.arg("wipe").toFloat();
  if (server.hasArg("pos"))  lyricsTrackPosSec = server.arg("pos").toInt();
  if (server.hasArg("dur"))  lyricsTrackDurSec = server.arg("dur").toInt();
  if (server.hasArg("active")) {
    if (server.arg("active").toInt() == 1) oledMode = OLED_MODE_LYRICS;
  }
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

inline void handleArtHTTP() {
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    body.trim();
    if (body.length() == 1024) {
      for (int i = 0; i < 512; i++) {
        char buf[3] = { body[i * 2], body[i * 2 + 1], '\0' };
        currentAlbumArt[i] = (uint8_t)strtol(buf, NULL, 16);
      }
      currentArtWidth = 64;
      currentArtHeight = 64;
      hasAlbumArt = true;
      server.send(200, "application/json", "{\"status\":\"ok\",\"size\":\"64x64\"}");
      return;
    } else if (body.length() == 576) {
      for (int i = 0; i < 288; i++) {
        char buf[3] = { body[i * 2], body[i * 2 + 1], '\0' };
        currentAlbumArt[i] = (uint8_t)strtol(buf, NULL, 16);
      }
      currentArtWidth = 48;
      currentArtHeight = 48;
      hasAlbumArt = true;
      server.send(200, "application/json", "{\"status\":\"ok\",\"size\":\"48x48\"}");
      return;
    }
  }
  server.send(400, "text/plain", "Expected 1024 hex characters for 64x64 artwork (or 576 for 48x48)");
}

inline void handleOledHTTP() {
  if (server.method() == HTTP_POST && server.hasArg("plain")) {
    String body = server.arg("plain");

    int p = findJsonVal(body, "mode");
    if (p >= 0) oledMode = body.substring(p).toInt();

    p = findJsonVal(body, "artPos");
    if (p >= 0) oledArtPos = body.substring(p).toInt();

    p = findJsonVal(body, "vis");
    if (p >= 0) oledVisStyle = body.substring(p).toInt();

    p = findJsonVal(body, "icon");
    if (p >= 0) oledShowIcon = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");

    p = findJsonVal(body, "prog");
    if (p >= 0) oledShowProgress = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");

    p = findJsonVal(body, "div");
    if (p >= 0) oledShowDivider = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");

    p = findJsonVal(body, "inv");
    if (p >= 0) {
      oledInverted = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");
      u8g2.sendF("c", oledInverted ? 0xa7 : 0xa6);
    }

    p = findJsonVal(body, "flip");
    if (p >= 0) {
      oledFlipped = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");
      u8g2.setDisplayRotation(oledFlipped ? U8G2_R2 : U8G2_R0);
    }

    p = findJsonVal(body, "pwr");
    if (p >= 0) {
      oledEnabled = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");
      u8g2.setPowerSave(oledEnabled ? 0 : 1);
    }

    p = findJsonVal(body, "bri");
    if (p >= 0) {
      oledContrast = (uint8_t)body.substring(p).toInt();
      u8g2.setContrast(oledContrast);
    }

    p = findJsonVal(body, "auto");
    if (p >= 0) oledAutoSwitch = body.substring(p).startsWith("true") || body.substring(p).startsWith("1");

    p = findJsonVal(body, "face");
    if (p >= 0) clockFace = constrain(body.substring(p).toInt(), 0, 7);

    p = findJsonVal(body, "text");
    if (p >= 0) {
      if (body[p] == '"') p++;
      int endQ = body.indexOf('"', p);
      if (endQ >= p) oledCustomText = body.substring(p, endQ);
    }
  }

  if (server.hasArg("mode")) oledMode = server.arg("mode").toInt();
  if (server.hasArg("artPos")) oledArtPos = server.arg("artPos").toInt();
  if (server.hasArg("vis")) oledVisStyle = server.arg("vis").toInt();
  if (server.hasArg("inv")) {
    oledInverted = server.arg("inv").toInt() > 0;
    u8g2.sendF("c", oledInverted ? 0xa7 : 0xa6);
  }
  if (server.hasArg("flip")) {
    oledFlipped = server.arg("flip").toInt() > 0;
    u8g2.setDisplayRotation(oledFlipped ? U8G2_R2 : U8G2_R0);
  }
  if (server.hasArg("pwr")) {
    oledEnabled = server.arg("pwr").toInt() > 0;
    u8g2.setPowerSave(oledEnabled ? 0 : 1);
  }
  if (server.hasArg("bri")) {
    oledContrast = (uint8_t)server.arg("bri").toInt();
    u8g2.setContrast(oledContrast);
  }
  if (server.hasArg("auto")) oledAutoSwitch = server.arg("auto").toInt() > 0;
  if (server.hasArg("face") || server.hasArg("clockface")) {
    int f = server.hasArg("face") ? server.arg("face").toInt() : server.arg("clockface").toInt();
    clockFace = constrain(f, 0, 7);
  }
  if (server.hasArg("text")) oledCustomText = server.arg("text");

  String json = "{";
  json += "\"mode\":" + String(oledMode) + ",";
  json += "\"face\":" + String(clockFace) + ",";
  json += "\"artPos\":" + String(oledArtPos) + ",";
  json += "\"vis\":" + String(oledVisStyle) + ",";
  json += "\"icon\":" + String(oledShowIcon ? "true" : "false") + ",";
  json += "\"prog\":" + String(oledShowProgress ? "true" : "false") + ",";
  json += "\"div\":" + String(oledShowDivider ? "true" : "false") + ",";
  json += "\"bri\":" + String(oledContrast) + ",";
  json += "\"inv\":" + String(oledInverted ? "true" : "false") + ",";
  json += "\"flip\":" + String(oledFlipped ? "true" : "false") + ",";
  json += "\"pwr\":" + String(oledEnabled ? "true" : "false") + ",";
  json += "\"auto\":" + String(oledAutoSwitch ? "true" : "false") + ",";
  json += "\"text\":\"" + oledCustomText + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

inline void handleStatus() {
  float temp = temperatureRead();
  uint32_t freeHeap = ESP.getFreeHeap() / 1024;
  uint32_t freePsram = ESP.getFreePsram() / 1024;

  String json = "";
  json.reserve(1024);
  json += "{";
  json += "\"power\":" + String(powerOn ? "true" : "false") + ",";
  json += "\"led_pin\":" + String(LED_PIN) + ",";
  json += "\"brightness\":" + String(brightness) + ",";
  json += "\"speed\":" + String(effectSpeed) + ",";
  json += "\"effect\":" + String(currentEffect) + ",";
  json += "\"bt_connected\":" + String(bleKeyboard.isConnected() ? "true" : "false") + ",";
  json += "\"media_title\":\"" + escapeJson(mediaTitle) + "\",";
  json += "\"media_artist\":\"" + escapeJson(mediaArtist) + "\",";
  json += "\"media_app\":\"" + escapeJson(mediaApp) + "\",";
  json += "\"media_pos\":" + String(mediaPos) + ",";
  json += "\"media_dur\":" + String(mediaDur) + ",";
  json += "\"media_playing\":" + String(mediaPlaying ? "true" : "false") + ",";
  json += "\"has_art\":" + String(hasAlbumArt ? "true" : "false") + ",";
  json += "\"oled_mode\":" + String(oledMode) + ",";
  json += "\"oled_face\":" + String(clockFace) + ",";
  json += "\"oled_art\":" + String(oledArtPos) + ",";
  json += "\"oled_vis\":" + String(oledVisStyle) + ",";
  json += "\"oled_bri\":" + String(oledContrast) + ",";
  json += "\"oled_inv\":" + String(oledInverted ? "true" : "false") + ",";
  json += "\"oled_flip\":" + String(oledFlipped ? "true" : "false") + ",";
  json += "\"oled_pwr\":" + String(oledEnabled ? "true" : "false") + ",";
  json += "\"oled_auto\":" + String(oledAutoSwitch ? "true" : "false") + ",";
  json += "\"os_state\":" + String(osState) + ",";
  json += "\"carousel_idx\":" + String(carouselIndex) + ",";
  json += "\"ble_mode\":" + String(bleMode) + ",";
  json += "\"srv_led\":" + String(serviceLeds ? "true" : "false") + ",";
  json += "\"srv_ble\":" + String(serviceBle ? "true" : "false") + ",";
  json += "\"srv_snd\":" + String(soundFxEnabled ? "true" : "false") + ",";
  json += "\"srv_sns\":" + String(serviceSensors ? "true" : "false") + ",";
  json += "\"srv_srv\":" + String(serviceServo ? "true" : "false") + ",";
  json += "\"srv_rgb\":" + String(serviceRgbInternal ? "true" : "false") + ",";
  json += "\"rgb_mode\":" + String(rgbInternalMode) + ",";
  json += "\"rgb_bri\":" + String(rgbInternalBrightness) + ",";
  json += "\"rgb_r\":" + String(rgbInternalR) + ",";
  json += "\"rgb_g\":" + String(rgbInternalG) + ",";
  json += "\"rgb_b\":" + String(rgbInternalB) + ",";
  json += "\"rgb_custom_r\":" + String(rgbCustomR) + ",";
  json += "\"rgb_custom_g\":" + String(rgbCustomG) + ",";
  json += "\"rgb_custom_b\":" + String(rgbCustomB) + ",";
  json += "\"rgb_cidx\":" + String(rgbCustomColorIdx) + ",";
  json += "\"active_game\":" + String(activeGameId) + ",";
  json += "\"game_state\":" + String(gameState) + ",";
  json += "\"game_score\":" + String(gameScore) + ",";
  json += "\"hs_snake\":" + String(gameHighScore[0]) + ",";
  json += "\"hs_pong\":" + String(gameHighScore[1]) + ",";
  json += "\"hs_inv\":" + String(gameHighScore[2]) + ",";
  json += "\"hs_flap\":" + String(gameHighScore[3]) + ",";
  json += "\"dist_cm\":" + String(sonarDistanceCm, 1) + ",";
  json += "\"air_fader\":" + String(airFaderMode) + ",";
  json += "\"pres_wake\":" + String(presenceWakeEnabled ? "true" : "false") + ",";
  json += "\"pres_dist\":" + String(presenceDistanceCm) + ",";
  json += "\"desk_presence\":" + String(deskPresenceDetected ? "true" : "false") + ",";
  json += "\"servo_deg\":" + String(servoAngle) + ",";
  json += "\"servo_mode\":" + String(servoMode) + ",";
  json += "\"gesture_on\":" + String(gestureControlEnabled ? "true" : "false") + ",";
  json += "\"order\":\"" + ledColorOrder + "\",";
  json += "\"calib_g\":" + String(calibG) + ",";
  json += "\"calib_r\":" + String(calibR) + ",";
  json += "\"calib_b\":" + String(calibB) + ",";
  json += "\"ssid\":\"" + String(WiFi.SSID()) + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  json += "\"cpu_freq\":" + String(ESP.getCpuFreqMHz()) + ",";
  json += "\"temp\":" + String(temp, 1) + ",";
  json += "\"free_heap\":" + String(freeHeap) + ",";
  json += "\"free_psram\":" + String(freePsram) + ",";
  json += "\"hw\":{";
  json += "\"led\":" + String(hwProfile.hasLeds ? "true" : "false") + ",";
  json += "\"led_cnt\":" + String(hwProfile.ledCount) + ",";
  json += "\"sonar\":" + String(hwProfile.hasSonar ? "true" : "false") + ",";
  json += "\"servo\":" + String(hwProfile.hasServo ? "true" : "false") + ",";
  json += "\"snd\":" + String(hwProfile.hasSpeaker ? "true" : "false") + ",";
  json += "\"audio\":" + String(hwProfile.hasAudioOut ? "true" : "false") + ",";
  json += "\"btns\":" + String(hwProfile.numNavButtons) + ",";
  json += "\"touch\":" + String(hwProfile.hasTouchButton ? "true" : "false") + ",";
  json += "\"ble_btn\":" + String(hwProfile.hasBleButton ? "true" : "false");
  json += "},";
  json += "\"pins\":{";
  json += "\"led\":" + String(hwPins.ledPin) + ",";
  json += "\"trig\":" + String(hwPins.sonarTrig) + ",";
  json += "\"echo\":" + String(hwPins.sonarEcho) + ",";
  json += "\"btn_l\":" + String(hwPins.btnLeft) + ",";
  json += "\"btn_r\":" + String(hwPins.btnRight) + ",";
  json += "\"btn_sel\":" + String(hwPins.btnSelect) + ",";
  json += "\"btn_ble\":" + String(hwPins.btnBle) + ",";
  json += "\"touch\":" + String(hwPins.touchPin) + ",";
  json += "\"servo\":" + String(hwPins.servoPin) + ",";
  json += "\"snd\":" + String(hwPins.speakerPin) + ",";
  json += "\"sda\":" + String(hwPins.oledSda) + ",";
  json += "\"scl\":" + String(hwPins.oledScl) + ",";
  json += "\"rgb\":" + String(hwPins.internalRgbPin);
  json += "},";
  json += "\"uptime\":\"" + getUptimeString() + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

inline void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  // Fast binary frame ingestion for 128x64 Video & GIF stream (1024 bytes)
  if (type == WStype_BIN && payload && length >= 1024) {
    uint8_t* src = payload;
    if (length > 1024 && payload[0] == 'V' && payload[1] == 'I' && payload[2] == 'D') {
      src = payload + 4;
    }
    memcpy(oledVideoBuffer, src, 1024);
    oledVideoNewFrame = true;
    oledMode = OLED_MODE_VIDEO;
    return;
  }

  if (type == WStype_TEXT && payload && length > 0) {
    const char* str = (const char*)payload;

    // Fast-path for Karaoke Synced Lyrics protocol (LRC:prev|curr|next|wipe|pos|dur)
    if (length > 4 && str[0] == 'L' && str[1] == 'R' && str[2] == 'C' && str[3] == ':') {
      String body((const char*)payload, length);
      int p1 = 4;
      int p2 = body.indexOf('|', p1);
      int p3 = (p2 > 0) ? body.indexOf('|', p2 + 1) : -1;
      int p4 = (p3 > 0) ? body.indexOf('|', p3 + 1) : -1;
      int p5 = (p4 > 0) ? body.indexOf('|', p4 + 1) : -1;
      int p6 = (p5 > 0) ? body.indexOf('|', p5 + 1) : -1;

      if (p2 > 0 && p3 > 0) {
        lyricsLinePrev = body.substring(p1, p2);
        lyricsLineCurr = body.substring(p2 + 1, p3);
        if (p4 > 0) {
          lyricsLineNext = body.substring(p3 + 1, p4);
          if (p5 > 0) {
            lyricsWipeProgress = body.substring(p4 + 1, p5).toFloat();
            if (p6 > 0) {
              lyricsTrackPosSec = body.substring(p5 + 1, p6).toInt();
              lyricsTrackDurSec = body.substring(p6 + 1).toInt();
            } else {
              lyricsTrackPosSec = body.substring(p5 + 1).toInt();
            }
          } else {
            lyricsWipeProgress = body.substring(p4 + 1).toFloat();
          }
        } else {
          lyricsLineNext = body.substring(p3 + 1);
        }
        oledMode = OLED_MODE_LYRICS;
        return;
      }
    }
    const char* iKey = nullptr;
    for (size_t k = 0; k + 4 < length; k++) {
      if (str[k] == '"' && str[k+1] == 'i' && str[k+2] == '"' && str[k+3] == ':') {
        iKey = str + k + 4;
        break;
      }
    }
    if (iKey) {
      const char* openB = nullptr;
      for (const char* p = iKey; p < str + length; p++) {
        if (*p == '[') { openB = p; break; }
        else if (*p != ' ' && *p != '\t') break;
      }
      if (openB) {
        int depth = 0;
        const char* closeB = nullptr;
        for (const char* p = openB; p < str + length; p++) {
          if (*p == '[') depth++;
          else if (*p == ']') {
            depth--;
            if (depth == 0) { closeB = p; break; }
          }
        }
        if (closeB && closeB > openB) {
          parseSegI(openB + 1, closeB - openB - 1);
          return;
        }
      }
    }

    String body((const char*)payload, length);

    if (body.indexOf("audiolvl") >= 0) {
      int idx = body.indexOf("audiolvl");
      int colon = body.indexOf(':', idx);
      if (colon > 0) {
        int val = body.substring(colon + 1).toInt();
        browserAudioLevel = constrain(val, 0, 255) / 255.0f;
        lastBrowserAudio = millis();
        return;
      }
    }

    if (body.indexOf("alarm") >= 0) {
      int alOnIdx = body.indexOf("alarmon");
      if (alOnIdx >= 0) {
        sunriseEnabled = body.indexOf("true", alOnIdx) > 0;
        sunriseTriggered = false;
      }
      int alIdx = body.indexOf("\"alarm\"");
      if (alIdx >= 0) {
        int q1 = body.indexOf('"', alIdx + 8);
        int q2 = body.indexOf('"', q1 + 1);
        if (q1 >= 0 && q2 > q1) {
          String timeStr = body.substring(q1 + 1, q2);
          int colon = timeStr.indexOf(':');
          if (colon > 0) {
            sunriseHour   = timeStr.substring(0, colon).toInt();
            sunriseMinute = timeStr.substring(colon + 1).toInt();
            Serial.printf("[ALARM] Sunrise alarm set: %02d:%02d, enabled=%s\n",
              sunriseHour, sunriseMinute, sunriseEnabled ? "YES" : "NO");
          }
        }
      }
      return;
    }

    parseJsonState(body);
  }
}

inline void setupWebServer() {
  server.enableCORS(true);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/index.htm", HTTP_GET, handleRoot);
  server.on("/index.html", HTTP_GET, handleRoot);

  server.on("/json", HTTP_GET, handleJsonState);
  server.on("/json", HTTP_POST, handleJsonStatePost);
  server.on("/json/state", HTTP_GET, handleJsonState);
  server.on("/json/state", HTTP_POST, handleJsonStatePost);
  server.on("/json/info", HTTP_GET, handleJsonInfo);
  server.on("/json/eff", HTTP_GET, handleJsonEff);
  server.on("/json/pal", HTTP_GET, handleJsonPal);
  server.on("/presets.json", HTTP_GET, handlePresets);
  server.on("/json/nodes", HTTP_GET, handleJsonNodes);
  server.on("/json/cfg", HTTP_GET, handleJsonCfg);

  server.on("/set", handleSet);
  server.on("/media", handleMediaHTTP);
  server.on("/art", HTTP_POST, handleArtHTTP);
  server.on("/status", handleStatus);
  server.on("/oled", handleOledHTTP);
  server.on("/lyrics", handleLyricsHTTP);
  server.begin();
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);

  Serial.println(">>> Web Server & WebSockets Listening on Port 80/81! <<<");
}

inline void handleWebServerLoop() {
  webSocket.loop();
  server.handleClient();
}
