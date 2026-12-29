#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "state.h"
#include "storage_cfg.h"
#include "input_manager.h"
#include "net_transport.h"
#include "hud_renderer.h"

HardwareConfig hwCfg;
SystemTelemetry sysTel;
MediaState mediaState;
PomodoroState pomoState;
HudState hudState;
U8G2* u8g2 = nullptr;

static unsigned long lastFrameMs = 0;

void triggerOsd(const String& msg, unsigned long durationMs) {
  hudState.osdText = msg;
  hudState.osdUntilMs = millis() + durationMs;
}

void sendPcAction(const char* cmd, const char* arg1, const char* arg2) {
  JsonDocument doc;
  doc["cmd"] = cmd;
  if (arg1) doc["arg1"] = arg1;
  if (arg2) doc["arg2"] = arg2;
  String out;
  serializeJson(doc, out);
  NetTransport::sendActionJson(out);
}

static void tickPomodoro() {
  if (!pomoState.running) return;
  unsigned long now = millis();
  if (now - pomoState.lastTickMs < 1000) return;
  pomoState.lastTickMs += 1000;

  if (pomoState.remainSec > 0) {
    pomoState.remainSec--;
  }
  if (pomoState.remainSec <= 0) {
    pomoState.running = false;
    if (!pomoState.isBreak) {
      pomoState.completed++;
      pomoState.isBreak = true;
      pomoState.remainSec = pomoState.breakMin * 60;
      sendPcAction("notify", "Pomodoro Done!", "Focus block finished. Take a 5m break.");
      triggerOsd("BREAK TIME!", 2400);
    } else {
      pomoState.isBreak = false;
      pomoState.remainSec = pomoState.workMin * 60;
      sendPcAction("notify", "Break Over!", "Ready for next focus session.");
      triggerOsd("BACK TO WORK!", 2400);
    }
    hudState.inScreensaver = false;
    InputMgr::switchPage(PAGE_POMODORO, +1);
  }
}

static void drawBootSplash(bool oledFound) {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->drawRFrame(2, 2, 124, 60, 4);
  u8g2->setFont(u8g2_font_6x12_tr);
  u8g2->drawStr(24, 24, "DeskHUD C3");
  u8g2->setFont(u8g2_font_5x7_tr);
  char buf[32];
  snprintf(buf, sizeof(buf), "SDA:%d SCL:%d %s", hwCfg.sdaPin, hwCfg.sclPin,
           hwCfg.isSh1106 ? "SH1106" : "SSD1306");
  u8g2->drawStr(14, 38, buf);
  u8g2->drawStr(14, 50, hwCfg.wifiSsid.length() ? "USB + WiFi Ready" : "USB + AP Setup Mode");
  u8g2->sendBuffer();
  (void)oledFound;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(250);
  randomSeed(esp_random());

  StorageCfg::load();
  bool oledOk = StorageCfg::initDisplay();
  InputMgr::setup();
  NetTransport::setup();

  hudState.lastInputMs = millis();
  drawBootSplash(oledOk);

  Serial.printf("{\"boot\":\"DeskHUD_C3\",\"oled\":%s,\"sda\":%d,\"scl\":%d,\"touch\":%d,\"btn\":%d}\n",
                oledOk ? "true" : "false", hwCfg.sdaPin, hwCfg.sclPin, hwCfg.touchPin, hwCfg.btnPin);
  delay(1000);
}

void loop() {
  InputMgr::loop();
  NetTransport::loop();
  tickPomodoro();

  // Auto-enter screensaver after idle timeout (unless on Pomodoro while running)
  if (!hudState.inScreensaver && hwCfg.idleSaverSec > 0) {
    bool blockSaver = (hudState.currentPage == PAGE_POMODORO && pomoState.running);
    if (!blockSaver && (millis() - hudState.lastInputMs) > (hwCfg.idleSaverSec * 1000UL)) {
      hudState.inScreensaver = true;
    }
  }

  unsigned long now = millis();
  if (now - lastFrameMs >= FRAME_INTERVAL_MS) {
    lastFrameMs = now;
    HudRenderer::render(u8g2);
  }
}
