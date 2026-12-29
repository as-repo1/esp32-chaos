#pragma once
#include <Arduino.h>
#include <IPAddress.h>
#include "config.h"

// ====================================================================
// Runtime Configuration & Shared Telemetry State
// ====================================================================

struct HardwareConfig {
  int8_t sdaPin      = DEFAULT_OLED_SDA;
  int8_t sclPin      = DEFAULT_OLED_SCL;
  int8_t touchPin    = DEFAULT_TOUCH_PIN;
  int8_t btnPin      = DEFAULT_BTN_PIN;
  bool   touchActiveHigh = true;
  bool   isSh1106    = DEFAULT_OLED_IS_SH1106;
  uint8_t contrast   = 220;
  uint16_t idleSaverSec = DEFAULT_IDLE_SAVR_SEC;
  String wifiSsid;
  String wifiPass;
};

struct NotificationItem {
  uint32_t id = 0;
  String app;
  String title;
  String body;
  String ts;
  bool unread = false;
};

static constexpr size_t MAX_NOTIFS = 8;
static constexpr size_t SPARK_LEN  = 32;
static constexpr size_t SPEC_BANDS = 16;

struct SystemTelemetry {
  // CPU & RAM
  uint8_t cpuPct = 0;
  uint8_t cpuTemp = 0;
  uint8_t ramPct = 0;
  float ramUsedGb = 0.0f;
  float ramTotalGb = 0.0f;

  // GPU
  uint8_t gpuPct = 0;
  uint8_t gpuTemp = 0;
  uint8_t vramPct = 0;
  String gpuName = "GPU";

  // Storage (/ and /home)
  uint8_t rootPct = 0;
  uint16_t rootFreeGb = 0;
  uint16_t rootTotalGb = 0;
  uint8_t homePct = 0;
  uint16_t homeFreeGb = 0;
  uint16_t homeTotalGb = 0;

  // Network
  float rxKbps = 0.0f;
  float txKbps = 0.0f;
  String pcIp = "--";
  String wifiSsid = "";
  bool vpnActive = false;
  uint16_t pingMs = 0;

  // Top processes (3 compact strings)
  String topProcs[3] = {"--", "--", "--"};

  // Clock & Weather
  String clockStr = "--:--";
  String secStr = "00";
  String dateStr = "DeskHUD C3";
  int8_t weatherTemp = 0;
  uint8_t weatherCode = 0; // 0=clear, 1=cloudy, 2=rain, 3=storm, 4=snow, 5=night
  bool hasWeather = false;
  String nextEvent = "";

  // Sparkline history buffers
  uint8_t cpuHist[SPARK_LEN] = {0};
  uint8_t rxHist[SPARK_LEN]  = {0};
  uint8_t txHist[SPARK_LEN]  = {0};
  uint8_t histIdx = 0;

  unsigned long lastUpdateMs = 0;
};

struct MediaState {
  uint8_t status = 0; // 0=stopped, 1=playing, 2=paused
  String title = "Nothing Playing";
  String artist = "Waiting for PC...";
  uint16_t posSec = 0;
  uint16_t durSec = 0;
  uint8_t volume = 50;
  bool micMuted = false;

  // Real-time 16-band audio spectrum (0..100) + smoothed peaks
  uint8_t bands[SPEC_BANDS] = {0};
  float smoothBands[SPEC_BANDS] = {0};
  float peakBands[SPEC_BANDS] = {0};
  uint8_t energy = 0; // Overall audio energy 0..100
  unsigned long lastSpectrumMs = 0;
};

struct PomodoroState {
  bool running = false;
  bool isBreak = false;
  uint16_t workMin = 25;
  uint16_t breakMin = 5;
  int32_t remainSec = 25 * 60;
  uint16_t completed = 0;
  unsigned long lastTickMs = 0;
};

struct HudState {
  // Navigation
  HudPage currentPage = PAGE_MEDIA;
  HudPage prevPage = PAGE_MEDIA;
  unsigned long transitionStartMs = 0;
  int8_t transitionDir = 1; // +1 slide left, -1 slide right

  bool inScreensaver = false;
  SaverMode saverMode = SAVER_CYBER_CAT;

  bool inJumpDock = false;
  uint8_t dockCursor = 0;

  // Sub-views & lists
  bool vitalsDeepView = false;
  uint8_t notifCursor = 0;
  uint8_t actionCursor = 0;

  // Notifications queue
  NotificationItem notifs[MAX_NOTIFS];
  uint8_t notifCount = 0;
  uint8_t unreadCount = 0;

  // Toast overlay
  bool toastActive = false;
  unsigned long toastUntilMs = 0;
  NotificationItem toastItem;

  // Short OSD banner (e.g. "MIC MUTED", "PLAY/PAUSE")
  String osdText;
  unsigned long osdUntilMs = 0;

  // Interaction timestamps
  unsigned long lastInputMs = 0;
  unsigned long lastPetMs = 0;
  bool petHappy = false;

  // Link status
  bool oledOk = false;
  uint8_t oledAddr = OLED_I2C_ADDR;
  bool wifiConnected = false;
  bool serialActive = false;
  bool udpActive = false;
  IPAddress pcUdpIp;
  uint16_t pcUdpPort = 0;
  unsigned long lastPcRxMs = 0;
};

extern HardwareConfig hwCfg;
extern SystemTelemetry sysTel;
extern MediaState mediaState;
extern PomodoroState pomoState;
extern HudState hudState;
