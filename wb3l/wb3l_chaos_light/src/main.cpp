#include "config.h"
#include "web_ui_gz.h"

extern "C" {
#include "lwip/apps/sntp.h"
#include <drv_model_pub.h>
#include <saradc_pub.h>
}

inline String ipStr(const IPAddress& ip) {
  return String(ip[0]) + "." + String(ip[1]) + "." + String(ip[2]) + "." + String(ip[3]);
}

// ====================================================================
// SNTP TIME HELPERS (avoiding newlib time() -> _gettimeofday collision)
// ====================================================================
static bool g_sntpStarted = false;
static long g_wb3lTzSec = DEFAULT_TZ_OFFSET;

void wb3lConfigTime(long tzSec) {
  g_wb3lTzSec = tzSec;
  if (!g_sntpStarted) {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, (char*)"pool.ntp.org");
    sntp_setservername(1, (char*)"time.google.com");
    sntp_init();
    g_sntpStarted = true;
  }
}

bool getLocalTime(struct tm* info) {
  struct timeval tv;
  if (gettimeofday(&tv, nullptr) != 0) return false;
  time_t now = tv.tv_sec;
  if (now < 1700000000L) return false;
  time_t local = now + g_wb3lTzSec;
  struct tm* p = gmtime(&local);
  if (!p) return false;
  *info = *p;
  return true;
}

// ====================================================================
// GLOBAL INSTANCES & STATE
// ====================================================================
WebServer server(80);
WebSocketsServer webSocket(WS_PORT);
WiFiUDP udpWled;
WiFiUDP udpDdp;
Preferences prefs;
BekenNeoPixel strip(DEFAULT_LED_COUNT, DEFAULT_LED_PIN, NEO_GRB + NEO_KHZ800);

uint8_t inputMode  = DEFAULT_INPUT_MODE; // 1 = Push Buttons, 2 = Disabled
int8_t inputBtnPin = BTN1_PIN;           // Left Button (P8)
int8_t btn2Pin     = BTN2_PIN;           // Right Button (P9)
uint8_t btn1S      = 1;  // Left 1x:   Power ON/OFF
uint8_t btn1D      = 3;  // Left 2x:   Prev LED Scene
uint8_t btn1L      = 6;  // Left Hold: Dim Down (Smooth)
uint8_t btn2S      = 2;  // Right 1x:  Next LED Scene
uint8_t btn2D      = 4;  // Right 2x:  Next Preset
uint8_t btn2L      = 7;  // Right Hold: Brighten Up (Smooth)
uint8_t btnCombo   = 13; // L+R Combo: Sleep Timer 30m
uint8_t presetCursor = 0;

bool powerOn       = true;
uint8_t briPct     = 70;
uint8_t speedPct   = 50;
uint8_t intenPct   = 50;
uint8_t satPct     = 100;
bool gammaOn       = true;
uint8_t activeFx   = 0;
uint8_t colR       = 255, colG = 180, colB = 84;
uint8_t colR2      = 59,  colG2 = 130, colB2 = 246;
bool reverseDir    = false;
bool mirrorCenter  = false;
bool playlistOn    = false;
unsigned long lastPlaylistMs = 0;
uint8_t playlistIdx = 0;

// Monitor Back Ambilight & Independent Wall Split Config
uint16_t monStart  = 1;
uint16_t monEnd    = 36;
bool monFlip       = false;
uint8_t ambZones   = 3;
uint8_t ambBgMode  = 0;
uint8_t ambBgR     = 255, ambBgG = 165, ambBgB = 80;
uint8_t ambBgBri   = 75;
uint8_t ambSmooth  = 45;
uint8_t ambBoost   = 135;
uint8_t ambAlways  = 0;
uint8_t splitWallFx = 0;
bool ambCrop       = true;
uint32_t favMask   = (1UL<<0)|(1UL<<1)|(1UL<<2)|(1UL<<5)|(1UL<<8)|(1UL<<10)|(1UL<<18)|(1UL<<19)|(1UL<<25)|(1UL<<28);

// Non-destructive strip visual feedback & /api/notify overlay
uint8_t stripFbKind = 0;
uint8_t stripFbVal = 0, stripFbR = 255, stripFbG = 255, stripFbB = 255;
uint16_t stripFbDurMs = 800;
unsigned long stripFbUntil = 0;
unsigned long pendingWifiAtMs = 0;

// LiPo Battery Monitoring (BK7231T internal ADC0 / external P23 ADC3 divider)
uint8_t batMode    = 0;     // 0=Internal Supply Rail (ADC0), 1=External P23 Divider (ADC3)
float batScale     = 2.0f;  // Divider multiplier (e.g. 2.0 for 1:2 divider)
uint16_t batCapMah = 1000;  // Battery capacity in mAh for runtime estimate
uint16_t batRaw    = 0;
uint16_t batMv     = 0;
float batMvAvg     = 0.0f;
uint8_t batPct     = 0;
uint16_t batLoadMa = 122;
uint16_t batRemMin = 0;
bool batOk         = false;
bool batLow        = false;

// Per-channel RGB calibration (50-100%) for exact color matching
uint8_t calR       = 100;
uint8_t calG       = 100;
uint8_t calB       = 100;

// 3-Zone Split Mode
struct ZoneCfg { bool en; uint8_t r; uint8_t g; uint8_t b; };
bool zonesOn = false;
ZoneCfg zones[3] = {
  { true, 255, 180, 84 },
  { true, 56,  189, 248 },
  { true, 168, 85,  247 }
};

// Custom Pixel Painter Mode
bool paintOn = false;
uint8_t paintBuf[MAX_LEDS * 3];

// 6 Persistent Presets
struct LightPreset {
  uint8_t fx, bri, spd, inten;
  uint8_t r, g, b, r2, g2, b2;
  bool mir, rev;
};
LightPreset presets[NUM_PRESETS] = {
  { 0,  75, 50, 50, 255, 175, 75,  255, 100, 40,  false, false },
  { 0,  90, 50, 50, 255, 244, 232, 200, 225, 255, false, false },
  { 2,  80, 45, 65, 0,   229, 255, 168, 85,  247, true,  false },
  { 10, 80, 40, 60, 255, 94,  58,  236, 72,  153, false, false },
  { 4,  25, 25, 50, 120, 80,  255, 40,  20,  120, false, false },
  { 1,  90, 75, 70, 255, 0,   128, 0,   229, 255, true,  false }
};

// Hardware & Network Settings
uint16_t ledCount = DEFAULT_LED_COUNT;
int8_t ledPin     = DEFAULT_LED_PIN;
String colorOrder = "GRB";
uint16_t maxMa    = DEFAULT_MAX_MA;
long tzOffsetSec  = DEFAULT_TZ_OFFSET;
String customSsid = "";
String customPass = "";

// Automations & Timers
bool srEn = false; uint8_t srH = 7, srM = 0, srDur = 15;
bool srActive = false;
unsigned long srStartMs = 0;

bool schEn = false; uint8_t schOnH = 18, schOnM = 30, schOffH = 23, schOffM = 30;
int lastAutoMinute = -1;

uint8_t pomoMode = 0; // 0=Off, 1=Focus(25m), 2=Break(5m)
unsigned long pomoEndMs = 0;
unsigned long timerEndMs = 0, timerTotalMs = 0;

// Non-destructive pixel buffers & Telemetry
uint8_t bufR[MAX_LEDS], bufG[MAX_LEDS], bufB[MAX_LEDS];
byte heat[MAX_LEDS];
uint16_t lastEstMa = 0;
uint32_t loopCounter = 0;
uint32_t loopHz = 0;
uint32_t renderUs = 0;

// Streaming & Test
bool streamingActive = false;
bool extSyncBadge    = false;
bool extUdpMute      = false;
unsigned long lastStreamMs = 0;
unsigned long lastExtUdpRxMs = 0;
unsigned long wsStreamMuteUntil = 0;
bool dirtyStream     = false;

bool testMode = false;
uint8_t testKind = 0; // 0=pixel chase, 1=R->G->B color order test
int testIdx   = 0;
unsigned long lastTestMs = 0;

unsigned long lastFrameMs = 0;
bool dirtyRender = true;
bool otaActive   = false;
String otaErr    = "";

void clearStreamForLocalUi() {
  bool wasStreaming = streamingActive;
  streamingActive = false;
  extSyncBadge = false;
  if (lastExtUdpRxMs > 0 && (millis() - lastExtUdpRxMs < 4000)) extUdpMute = true;
  wsStreamMuteUntil = millis() + 4500;
  if (wasStreaming) webSocket.broadcastTXT("{\"streamStop\":1}");
}

void triggerStripFeedback(uint8_t kind, uint8_t val, uint8_t r, uint8_t g, uint8_t b, uint16_t durMs = 800) {
  stripFbKind = kind; stripFbVal = val; stripFbR = r; stripFbG = g; stripFbB = b;
  stripFbDurMs = max((uint16_t)100, durMs);
  stripFbUntil = millis() + stripFbDurMs;
  dirtyRender = true;
}

const char* const SCENE_NAMES[NUM_SCENES] = {
  "Solid", "Rainbow", "Aurora", "Candle", "Breathing", "Comet",
  "Scanner", "Twinkle", "Ocean", "Color Fade", "Sunset Glow", "Dual Chase",
  "Lightning", "Meteor", "Bouncing", "Confetti", "Plasma", "Party Strobe",
  "Cozy Fire", "Cyberpunk", "Matrix", "Lava Lamp", "Glitter", "Dual Breathe",
  "Theater Chase", "Fireflies", "Raindrops", "Ping-Pong",
  "Vaporwave", "Binary Pulse", "Plasma Ripple", "Police Siren"
};

static uint8_t gammaTbl[256];

void buildGammaTable() {
  for (int i = 0; i < 256; i++) {
    gammaTbl[i] = (i == 0) ? 0 : (uint8_t)constrain((int)(255.0f * powf((float)i / 255.0f, 1.6f) + 0.5f), 1, 255);
  }
}

uint8_t batMvToPct(uint16_t mv) {
  static const uint16_t mvTbl[11] = { 3300, 3500, 3620, 3700, 3750, 3790, 3840, 3900, 3980, 4080, 4180 };
  if (mv <= mvTbl[0]) return 0;
  if (mv >= mvTbl[10]) return 100;
  for (int i = 0; i < 10; i++) {
    if (mv <= mvTbl[i + 1]) {
      return (uint8_t)(i * 10 + (int)(mv - mvTbl[i]) * 10 / (int)(mvTbl[i + 1] - mvTbl[i]));
    }
  }
  return 100;
}

uint16_t calcBatLoadMa() {
  uint16_t ledIdle = (uint16_t)(ledCount * 0.8f + 0.5f);
  uint16_t stripMa = (powerOn && lastEstMa > 0) ? lastEstMa : ledIdle;
  return (uint16_t)(stripMa + 75); // +~75mA BK7231T Wi-Fi active draw
}

uint16_t calcBatRemMin(uint16_t loadMa) {
  if (!batOk || loadMa == 0) return 0;
  float usableMah = (float)batCapMah * ((float)batPct / 100.0f) * 0.90f;
  float mins = (usableMah / (float)loadMa) * 60.0f;
  return (uint16_t)constrain((int)(mins + 0.5f), 0, 9999);
}

void updateBattery() {
  static uint16_t adcSamples[4];
  UINT32 status = SARADC_FAILURE;
  saradc_desc_t adc;
  saradc_config_param_init(&adc);
  adc.channel = (batMode == 1) ? 3 : 0; // 0=Internal VBAT/VDD, 3=P23 external divider
  adc.mode = ADC_CONFIG_MODE_CONTINUE | ADC_CONFIG_MODE_SHOULD_OFF;
  adc.pData = adcSamples;
  adc.data_buff_size = 4;

  DD_HANDLE handle = ddev_open(SARADC_DEV_NAME, &status, (UINT32)&adc);
  if (handle == DD_HANDLE_UNVALID || status != SARADC_SUCCESS) {
    if (handle != DD_HANDLE_UNVALID) ddev_close(handle);
    return;
  }

  unsigned long t0 = millis();
  while (adc.current_sample_data_cnt < 4 && (millis() - t0) < 25) {
    delay(1);
  }
  UINT8 runStop = 0;
  ddev_control(handle, SARADC_CMD_RUN_OR_STOP_ADC, &runStop);
  ddev_close(handle);

  if (adc.current_sample_data_cnt == 0) return;
  uint32_t sum = 0;
  uint8_t n = adc.current_sample_data_cnt;
  for (uint8_t i = 0; i < n; i++) sum += adcSamples[i];
  uint16_t raw = (uint16_t)(sum / n);
  batRaw = raw;

  // BK7231T SARADC is 12-bit (0..4096) with 0..2.4 V full-scale range.
  // (SDK saradc_calculate() assumes 10-bit 0x55..0x354 calibration and overflows on 12-bit raw values.)
  float pinV = ((float)raw / 4096.0f) * 2.4f;
  float mv = pinV * 1000.0f * batScale;
  if (mv < 1000.0f || mv > 6000.0f) {
    batOk = false;
    return;
  }
  batMvAvg = (batMvAvg < 100.0f) ? mv : (batMvAvg * 0.78f + mv * 0.22f);
  batMv = (uint16_t)(batMvAvg + 0.5f);
  batPct = batMvToPct(batMv);
  batOk = true;
  batLow = (batPct <= 20);
  batLoadMa = calcBatLoadMa();
  batRemMin = calcBatRemMin(batLoadMa);
}

bool nvsDirty = false;
unsigned long lastChangeMs = 0;
void markDirty();

int wifiAttemptIdx = 0;
unsigned long lastWifiProbeMs = 0;

// ====================================================================
// STRIP HARDWARE & NON-DESTRUCTIVE RENDERER
// ====================================================================
neoPixelType parseNeoOrder(const String& ord) {
  if (ord == "RGB") return NEO_RGB + NEO_KHZ800;
  if (ord == "BRG") return NEO_BRG + NEO_KHZ800;
  if (ord == "GBR") return NEO_GBR + NEO_KHZ800;
  if (ord == "RBG") return NEO_RBG + NEO_KHZ800;
  if (ord == "BGR") return NEO_BGR + NEO_KHZ800;
  return NEO_GRB + NEO_KHZ800;
}

void initStrip() {
  static bool stripStarted = false;
  if (stripStarted) { strip.clear(); strip.show(); }
  strip.updateLength(ledCount);
  strip.updateType(parseNeoOrder(colorOrder));
  strip.setPin(ledPin);
  strip.begin();
  strip.setBrightness(255);
  stripStarted = true;
  dirtyRender = true;
  Serial.printf("[LED] %u LEDs ready on P%d (%s)\n", ledCount, ledPin, colorOrder.c_str());
}

void hsvToRgb(uint16_t h, uint8_t s, uint8_t v, uint8_t& outR, uint8_t& outG, uint8_t& outB) {
  uint32_t packed = BekenNeoPixel::gamma32(BekenNeoPixel::ColorHSV(h, s, v));
  outR = (packed >> 16) & 0xFF;
  outG = (packed >> 8) & 0xFF;
  outB = packed & 0xFF;
}

void clearBuffer() {
  memset(bufR, 0, ledCount);
  memset(bufG, 0, ledCount);
  memset(bufB, 0, ledCount);
}

void fadeBuffer(uint8_t amt) {
  uint16_t keep = 255 - amt;
  for (int i = 0; i < ledCount; i++) {
    bufR[i] = (bufR[i] * keep) >> 8;
    bufG[i] = (bufG[i] * keep) >> 8;
    bufB[i] = (bufB[i] * keep) >> 8;
  }
}

void pushBufferToStrip() {
  bool splitIdle = (ambAlways == 1 && !streamingActive && !testMode && !srActive && pomoMode == 0 && !paintOn && !zonesOn);

  bool hasFb = (stripFbKind > 0 && (long)(stripFbUntil - millis()) > 0);
  if (!powerOn && !testMode && !srActive && !hasFb) {
    lastEstMa = 0;
    strip.clear();
    strip.show();
    strip.show();
    return;
  }

  float effectiveBri = briPct;
  if (timerEndMs > 0 && timerTotalMs > 0 && !testMode) {
    long rem = (long)(timerEndMs - millis());
    if (rem <= 0) {
      timerEndMs = 0; timerTotalMs = 0; powerOn = false; markDirty();
      if (!hasFb) { lastEstMa = 0; strip.clear(); strip.show(); return; }
    } else {
      effectiveBri *= constrain((float)rem / (float)timerTotalMs, 0.05f, 1.0f);
    }
  }

  float fBri = testMode ? 0.65f : (srActive ? 0.85f : (effectiveBri / 100.0f));
  float scale = fBri * fBri * 0.35f + fBri * 0.65f;
  if (fBri > 0.0f && scale < 0.035f) scale = 0.035f;

  // Apply 1.6 perceptual color gamma lookup table when gammaOn is enabled
  bool applyRgbGamma = gammaOn && !testMode && (streamingActive || zonesOn || paintOn || srActive || pomoMode > 0 ||
                        activeFx == 0 || activeFx == 4 || activeFx == 5 || activeFx == 6 ||
                        activeFx == 7 || activeFx == 10 || activeFx == 11 || activeFx == 13 ||
                        activeFx == 14 || activeFx == 18 || activeFx == 19 || activeFx == 20 ||
                        activeFx == 22 || activeFx == 23 || activeFx == 24 || activeFx == 25 ||
                        activeFx == 26 || activeFx == 27 || activeFx == 28 || activeFx == 29 ||
                        activeFx == 31);

  auto applySat = [&](uint8_t& r, uint8_t& g, uint8_t& b) {
    if (satPct >= 100) return;
    float lum = (r * 0.299f + g * 0.587f + b * 0.114f);
    float k = (float)satPct / 100.0f;
    r = (uint8_t)constrain((int)(lum + (r - lum) * k + 0.5f), 0, 255);
    g = (uint8_t)constrain((int)(lum + (g - lum) * k + 0.5f), 0, 255);
    b = (uint8_t)constrain((int)(lum + (b - lum) * k + 0.5f), 0, 255);
  };

  uint32_t sumCh = 0;
  for (int i = 0; i < ledCount; i++) sumCh += bufR[i] + bufG[i] + bufB[i];
  float estMa = (ledCount * 0.8f) + ((sumCh * scale * 20.0f) / 255.0f);

  if (maxMa > 0 && !testMode && estMa > maxMa && estMa > 1.0f) {
    float avail = max(50.0f, (float)maxMa - (ledCount * 0.8f));
    float activeMa = (sumCh * scale * 20.0f) / 255.0f;
    if (activeMa > 1.0f) {
      scale *= (avail / activeMa);
      estMa = (float)maxMa;
    }
  }
  lastEstMa = (uint16_t)estMa;

  uint16_t msIdx = constrain(monStart, (uint16_t)1, ledCount) - 1;
  uint16_t meIdx = constrain(monEnd, (uint16_t)(msIdx + 1), ledCount) - 1;
  unsigned long nowMs = millis();

  for (int i = 0; i < ledCount; i++) {
    uint8_t r = 0, g = 0, b = 0;
    if (powerOn || testMode || srActive) {
      int src = i;
      if (!testMode && !streamingActive && !zonesOn && !paintOn && !srActive && pomoMode == 0) {
        if (mirrorCenter) {
          int half = ledCount / 2;
          src = (i <= half) ? i : (ledCount - 1 - i);
          src = constrain(src * 2, 0, ledCount - 1);
        }
        if (reverseDir) src = ledCount - 1 - src;
      }
      uint8_t rr8 = bufR[src], gg8 = bufG[src], bb8 = bufB[src];
      if (splitIdle && (i < (int)msIdx || i > (int)meIdx)) {
        if (ambBgMode == 1) {
          rr8 = ambBgR; gg8 = ambBgG; bb8 = ambBgB;
          float bk = (float)ambBgBri / 100.0f;
          rr8 = (uint8_t)(rr8 * bk); gg8 = (uint8_t)(gg8 * bk); bb8 = (uint8_t)(bb8 * bk);
        } else if (ambBgMode == 2) {
          rr8 = gg8 = bb8 = 0;
        } else if (splitWallFx == 1) {
          uint16_t wh = (uint16_t)((uint32_t)(nowMs * 18) + (uint32_t)i * (65536UL / max((uint16_t)1, ledCount)));
          hsvToRgb(wh, 235, 220, rr8, gg8, bb8);
          float bk = (float)ambBgBri / 100.0f;
          rr8 = (uint8_t)(rr8 * bk); gg8 = (uint8_t)(gg8 * bk); bb8 = (uint8_t)(bb8 * bk);
        }
      }
      if (!testMode) applySat(rr8, gg8, bb8);
      float cr = testMode ? 1.0f : ((float)calR / 100.0f);
      float cg = testMode ? 1.0f : ((float)calG / 100.0f);
      float cb = testMode ? 1.0f : ((float)calB / 100.0f);
      float rr = (applyRgbGamma ? (float)gammaTbl[rr8] : (float)rr8) * cr;
      float gg = (applyRgbGamma ? (float)gammaTbl[gg8] : (float)gg8) * cg;
      float bb = (applyRgbGamma ? (float)gammaTbl[bb8] : (float)bb8) * cb;
      r = (uint8_t)constrain((int)(rr * scale + 0.5f), 0, 255);
      g = (uint8_t)constrain((int)(gg * scale + 0.5f), 0, 255);
      b = (uint8_t)constrain((int)(bb * scale + 0.5f), 0, 255);
    }

    // Non-destructive strip feedback & /api/notify overlay (scaled by brightness & current budget)
    if (hasFb) {
      long rem = (long)(stripFbUntil - nowMs);
      float fbScale = max(scale, 0.14f);
      if (maxMa > 0) {
        float fullEst = (ledCount * 0.8f) + (ledCount * 3.0f * fbScale * 20.0f);
        if (fullEst > maxMa && fullEst > 1.0f) {
          float avail = max(40.0f, (float)maxMa - (ledCount * 0.8f));
          fbScale *= (avail / max(1.0f, fullEst - (ledCount * 0.8f)));
        }
      }
      if (stripFbKind == 1) { // Brightness bar
        int lit = constrain((int)((stripFbVal * ledCount) / 100), 1, ledCount);
        if (i < lit) {
          r = (uint8_t)constrain((int)(255 * fbScale + 0.5f), 0, 255);
          g = (uint8_t)constrain((int)(245 * fbScale + 0.5f), 0, 255);
          b = (uint8_t)constrain((int)(225 * fbScale + 0.5f), 0, 255);
        } else {
          r = (uint8_t)(r * 0.2f); g = (uint8_t)(g * 0.2f); b = (uint8_t)(b * 0.2f);
        }
      } else if (stripFbKind == 2 || stripFbKind == 3) { // Edge pulse / notify
        float half = max(50.0f, (float)stripFbDurMs * 0.5f);
        float pulse = (rem > half) ? (((float)stripFbDurMs - (float)rem) / half) : ((float)rem / half);
        pulse = constrain(pulse, 0.0f, 1.0f);
        int edge = max(3, (int)(ledCount / 6));
        if (stripFbKind == 3 || i < edge || i >= (int)ledCount - edge) {
          float fr = stripFbR * fbScale, fg = stripFbG * fbScale, fb = stripFbB * fbScale;
          r = (uint8_t)constrain((int)(r * (1.0f - pulse) + fr * pulse), 0, 255);
          g = (uint8_t)constrain((int)(g * (1.0f - pulse) + fg * pulse), 0, 255);
          b = (uint8_t)constrain((int)(b * (1.0f - pulse) + fb * pulse), 0, 255);
        }
      }
    }

    strip.setPixelColor(i, r, g, b);
  }
  unsigned long _t0 = micros();
  strip.show();
  renderUs = (uint32_t)(micros() - _t0);
}

// ====================================================================
// EFFECTS & AUTOMATION RENDERING (32 SCENES)
// ====================================================================
void applyPreset(int id) {
  id = constrain(id, 0, NUM_PRESETS - 1);
  clearStreamForLocalUi();
  srActive = false; pomoMode = 0;
  LightPreset& p = presets[id];
  activeFx = p.fx; briPct = p.bri; speedPct = p.spd; intenPct = p.inten;
  colR = p.r; colG = p.g; colB = p.b;
  colR2 = p.r2; colG2 = p.g2; colB2 = p.b2;
  mirrorCenter = p.mir; reverseDir = p.rev;
  zonesOn = false; paintOn = false; powerOn = true;
  dirtyRender = true;
}

void updateEffects() {
  unsigned long now = millis();

  // Tick & expire strip feedback overlay smoothly
  static unsigned long lastFbTick = 0;
  if (stripFbKind > 0) {
    if ((long)(stripFbUntil - now) <= 0) {
      stripFbKind = 0;
      dirtyRender = true;
    } else if (now - lastFbTick >= 32) {
      lastFbTick = now;
      dirtyRender = true;
    }
  }

  if (testMode) {
    if (testKind == 1) { // Pure R -> G -> B order check (900ms each)
      if (lastTestMs > 0 && (now - lastTestMs < 900)) return;
      lastTestMs = now;
      if (testIdx >= 3) {
        testMode = false; testKind = 0; dirtyRender = true; return;
      }
      uint8_t tr = (testIdx == 0) ? 255 : 0;
      uint8_t tg = (testIdx == 1) ? 255 : 0;
      uint8_t tb = (testIdx == 2) ? 255 : 0;
      for (int i = 0; i < ledCount; i++) { bufR[i] = tr; bufG[i] = tg; bufB[i] = tb; }
      testIdx++;
      pushBufferToStrip();
      return;
    }
    if (now - lastTestMs < 28) return;
    lastTestMs = now;
    clearBuffer();
    if (testIdx < ledCount) {
      bufR[testIdx] = 255; bufG[testIdx] = 255; bufB[testIdx] = 255;
      if (testIdx > 0) { bufR[testIdx-1] = 60; bufG[testIdx-1] = 160; bufB[testIdx-1] = 255; }
      testIdx++;
      pushBufferToStrip();
    } else {
      testMode = false; dirtyRender = true;
    }
    return;
  }

  if (streamingActive) {
    if (now - lastStreamMs > 2500) {
      streamingActive = false; extSyncBadge = false; dirtyRender = true;
    } else {
      if (dirtyStream) { dirtyStream = false; pushBufferToStrip(); }
      return;
    }
  }

  if (srActive) {
    unsigned long durMs = (unsigned long)max((uint8_t)1, srDur) * 60000UL;
    unsigned long elapsed = now - srStartMs;
    if (elapsed >= durMs) {
      srActive = false;
      powerOn = true; briPct = 85; activeFx = 0; paintOn = false;
      colR = 255; colG = 242; colB = 220;
      dirtyRender = true;
    } else {
      if (now - lastFrameMs < 200) return;
      lastFrameMs = now;
      float t = (float)elapsed / (float)durMs;
      uint8_t r = 255, g = (uint8_t)(20 + t * 222), b = (uint8_t)(t * t * 220);
      float lum = 0.08f + t * 0.92f;
      for (int i = 0; i < ledCount; i++) {
        bufR[i] = (uint8_t)(r * lum); bufG[i] = (uint8_t)(g * lum); bufB[i] = (uint8_t)(b * lum);
      }
      pushBufferToStrip();
      return;
    }
  }

  if (pomoMode > 0) {
    if ((long)(pomoEndMs - now) <= 0) {
      if (pomoMode == 1) { pomoMode = 2; pomoEndMs = now + 5UL * 60000UL; }
      else { pomoMode = 1; pomoEndMs = now + 25UL * 60000UL; }
    }
    if (now - lastFrameMs < 40) return;
    lastFrameMs = now;
    if (pomoMode == 1) {
      for (int i = 0; i < ledCount; i++) { bufR[i] = 255; bufG[i] = 225; bufB[i] = 185; }
    } else {
      static float pPhase = 0; pPhase += 0.07f;
      float wave = 0.25f + 0.75f * ((sinf(pPhase) + 1.0f) * 0.5f);
      for (int i = 0; i < ledCount; i++) {
        bufR[i] = (uint8_t)(20 * wave); bufG[i] = (uint8_t)(220 * wave); bufB[i] = (uint8_t)(235 * wave);
      }
    }
    pushBufferToStrip();
    return;
  }

  if (playlistOn && powerOn && (now - lastPlaylistMs > 25000)) {
    lastPlaylistMs = now;
    playlistIdx = (playlistIdx + 1) % NUM_PRESETS;
    applyPreset(playlistIdx);
  }

  if (!powerOn) {
    if (dirtyRender) { dirtyRender = false; pushBufferToStrip(); }
    return;
  }

  bool splitAnim = (ambAlways == 1 && ambBgMode == 0 && splitWallFx == 1 && !paintOn && !zonesOn);
  if (splitAnim && (now - lastFrameMs >= 36)) dirtyRender = true;

  if (paintOn) {
    if (dirtyRender || timerEndMs > 0) {
      if (!dirtyRender && (now - lastFrameMs < 250)) return;
      lastFrameMs = now; dirtyRender = false;
      for (int i = 0; i < ledCount; i++) {
        bufR[i] = paintBuf[i*3]; bufG[i] = paintBuf[i*3+1]; bufB[i] = paintBuf[i*3+2];
      }
      pushBufferToStrip();
    }
    return;
  }

  if (zonesOn) {
    if (dirtyRender || timerEndMs > 0) {
      if (!dirtyRender && (now - lastFrameMs < 250)) return;
      lastFrameMs = now; dirtyRender = false;
      int z1 = ledCount / 3, z2 = (ledCount * 2) / 3;
      for (int i = 0; i < ledCount; i++) {
        int zi = (i < z1) ? 0 : ((i < z2) ? 1 : 2);
        if (zones[zi].en) { bufR[i] = zones[zi].r; bufG[i] = zones[zi].g; bufB[i] = zones[zi].b; }
        else { bufR[i] = 0; bufG[i] = 0; bufB[i] = 0; }
      }
      pushBufferToStrip();
    }
    return;
  }

  if (activeFx == 0) {
    if (dirtyRender || timerEndMs > 0) {
      if (!dirtyRender && (now - lastFrameMs < 250)) return;
      lastFrameMs = now; dirtyRender = false;
      for (int i = 0; i < ledCount; i++) { bufR[i] = colR; bufG[i] = colG; bufB[i] = colB; }
      pushBufferToStrip();
    }
    return;
  }

  unsigned long interval = map(speedPct, 5, 100, 58, 14);
  if (!dirtyRender && (now - lastFrameMs < interval)) return;
  lastFrameMs = now;
  dirtyRender = false;
  float spread = 0.5f + (intenPct / 100.0f) * 1.5f;

  switch (activeFx) {
    case 1: { // Rainbow
      static uint16_t hueBase = 0;
      hueBase += (uint16_t)(250 + speedPct * 4);
      for (int i = 0; i < ledCount; i++) {
        uint16_t h = hueBase + (uint16_t)((uint32_t)((float)i * 65536.0f * spread / max((uint16_t)1, ledCount)));
        hsvToRgb(h, 255, 255, bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 2: { // Aurora
      static float phase = 0; phase += 0.05f;
      for (int i = 0; i < ledCount; i++) {
        float v1 = sinf(i * 0.13f * spread + phase);
        float v2 = sinf(i * 0.07f - phase * 0.7f);
        hsvToRgb((uint16_t)(27000 + ((v1 + v2 + 2.0f) * 0.25f) * 26000), 240, 235, bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 3: { // Candle
      int cooling = map(intenPct, 5, 100, 14, 5);
      for (int i = 0; i < ledCount; i++) heat[i] = constrain((int)heat[i] - random(0, cooling), 0, 255);
      for (int k = ledCount - 1; k >= 2; k--) heat[k] = (heat[k-1] + heat[k-2] + heat[k-2]) / 3;
      if (random(100) < 65) { int s = random(0, min((int)ledCount, 6)); heat[s] = constrain((int)heat[s] + random(140, 255), 0, 255); }
      if (random(100) < 65 && ledCount > 6) { int s = ledCount - 1 - random(0, 6); heat[s] = constrain((int)heat[s] + random(140, 255), 0, 255); }
      for (int i = 0; i < ledCount; i++) {
        byte t192 = (heat[i] * 191) / 255, ramp = (t192 & 0x3F) << 2;
        if (t192 > 0x80)      { bufR[i] = 255; bufG[i] = 255;  bufB[i] = ramp; }
        else if (t192 > 0x40) { bufR[i] = 255; bufG[i] = ramp; bufB[i] = 0; }
        else                  { bufR[i] = ramp; bufG[i] = 0;   bufB[i] = 0; }
      }
      break;
    }
    case 4: { // Breathing
      static float bPhase = 0; bPhase += 0.055f;
      float wave = (sinf(bPhase) + 1.0f) * 0.5f;
      float level = 0.06f + (wave * wave * 0.94f);
      for (int i = 0; i < ledCount; i++) {
        bufR[i] = (uint8_t)(colR * level); bufG[i] = (uint8_t)(colG * level); bufB[i] = (uint8_t)(colB * level);
      }
      break;
    }
    case 5: { // Comet
      static int pos = 0, dir = 1;
      fadeBuffer(map(intenPct, 5, 100, 85, 22));
      pos += dir;
      if (pos >= (int)ledCount - 1) { pos = ledCount - 1; dir = -1; } else if (pos <= 0) { pos = 0; dir = 1; }
      bufR[pos] = 255; bufG[pos] = 255; bufB[pos] = 255;
      int tail = pos - dir;
      if (tail >= 0 && tail < ledCount) { bufR[tail] = colR; bufG[tail] = colG; bufB[tail] = colB; }
      break;
    }
    case 6: { // Scanner
      static int sPos = 0, sDir = 1;
      fadeBuffer(map(intenPct, 5, 100, 80, 20));
      sPos += sDir;
      if (sPos >= (int)ledCount - 1) { sPos = ledCount - 1; sDir = -1; } else if (sPos <= 0) { sPos = 0; sDir = 1; }
      bufR[sPos] = colR; bufG[sPos] = colG; bufB[sPos] = colB;
      if (sPos - 1 >= 0) { bufR[sPos-1] = colR2; bufG[sPos-1] = colG2; bufB[sPos-1] = colB2; }
      break;
    }
    case 7: { // Twinkle
      fadeBuffer(26);
      if (random(10) < map(intenPct, 5, 100, 2, 8)) {
        int p = random(0, ledCount); bool u2 = random(3) == 0;
        bufR[p] = u2 ? colR2 : colR; bufG[p] = u2 ? colG2 : colG; bufB[p] = u2 ? colB2 : colB;
      }
      break;
    }
    case 8: { // Ocean
      static float wPhase = 0; wPhase += 0.055f;
      for (int i = 0; i < ledCount; i++) {
        float w = (sinf(i * 0.2f * spread + wPhase) + 1.0f) * 0.5f;
        hsvToRgb((uint16_t)(30000 + w * 11000), 235, (uint8_t)(85 + w * 170), bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 9: { // Color Fade
      static uint16_t fHue = 0; fHue += 220;
      uint8_t r, g, b; hsvToRgb(fHue, 255, 255, r, g, b);
      for (int i = 0; i < ledCount; i++) { bufR[i] = r; bufG[i] = g; bufB[i] = b; }
      break;
    }
    case 10: { // Sunset Glow
      static float sPhase = 0; sPhase += 0.035f;
      for (int i = 0; i < ledCount; i++) {
        float t = (sinf((i * 0.1f * spread) + sPhase) + 1.0f) * 0.5f;
        bufR[i] = (uint8_t)(colR * (1.0f - t) + colR2 * t);
        bufG[i] = (uint8_t)(colG * (1.0f - t) + colG2 * t);
        bufB[i] = (uint8_t)(colB * (1.0f - t) + colB2 * t);
      }
      break;
    }
    case 11: { // Dual Chase
      static float cPhase = 0; cPhase += 0.16f;
      int seg = max(2L, map(intenPct, 5, 100, 10, 3));
      for (int i = 0; i < ledCount; i++) {
        bool first = (((i + (int)cPhase) / seg) % 2) == 0;
        bufR[i] = first ? colR : colR2; bufG[i] = first ? colG : colG2; bufB[i] = first ? colB : colB2;
      }
      break;
    }
    case 12: { // Lightning Storm
      fadeBuffer(55);
      for (int i = 0; i < ledCount; i++) {
        if (bufR[i] < 10 && bufB[i] < 25) { bufR[i] = 8; bufG[i] = 12; bufB[i] = 28; }
      }
      if (random(100) < map(intenPct, 5, 100, 3, 14)) {
        int start = random(0, max(1, (int)ledCount - 8));
        int avail = max(1, (int)ledCount - start);
        int minLen = min(6, avail);
        int maxLen = min(avail, 28);
        int len = (maxLen > minLen) ? random(minLen, maxLen + 1) : minLen;
        for (int i = start; i < start + len; i++) { bufR[i] = 235; bufG[i] = 245; bufB[i] = 255; }
      }
      break;
    }
    case 13: { // Meteor Shower
      static int mPos = 0;
      for (int i = 0; i < ledCount; i++) {
        if (random(10) > 4) {
          uint8_t d = random(25, 65);
          bufR[i] = (bufR[i] * (255 - d)) >> 8;
          bufG[i] = (bufG[i] * (255 - d)) >> 8;
          bufB[i] = (bufB[i] * (255 - d)) >> 8;
        }
      }
      mPos = (mPos + 1) % (ledCount + 12);
      if (mPos < ledCount) {
        bufR[mPos] = 255; bufG[mPos] = 255; bufB[mPos] = 255;
        if (mPos > 0) { bufR[mPos-1] = colR; bufG[mPos-1] = colG; bufB[mPos-1] = colB; }
      }
      break;
    }
    case 14: { // Bouncing Balls
      static float bPos[3] = { 0.1f, 0.5f, 0.85f };
      static float bVel[3] = { 0.0f, 0.01f, -0.02f };
      fadeBuffer(60);
      for (int k = 0; k < 3; k++) {
        bVel[k] -= 0.0022f;
        bPos[k] += bVel[k];
        if (bPos[k] <= 0.0f) { bPos[k] = 0.0f; bVel[k] = 0.048f + (k * 0.008f); }
        int px = (ledCount > 1) ? constrain((int)(bPos[k] * (ledCount - 1)), 0, ledCount - 1) : 0;
        if (k == 0) { bufR[px] = colR; bufG[px] = colG; bufB[px] = colB; }
        else if (k == 1) { bufR[px] = colR2; bufG[px] = colG2; bufB[px] = colB2; }
        else { bufR[px] = 255; bufG[px] = 255; bufB[px] = 255; }
      }
      break;
    }
    case 15: { // Confetti
      fadeBuffer(20);
      int pops = map(intenPct, 5, 100, 1, 4);
      for (int k = 0; k < pops; k++) {
        int p = random(0, ledCount);
        uint8_t r, g, b;
        hsvToRgb(random(0, 65535), 240, 255, r, g, b);
        bufR[p] = r; bufG[p] = g; bufB[p] = b;
      }
      break;
    }
    case 16: { // Plasma
      static float pT = 0; pT += 0.06f;
      for (int i = 0; i < ledCount; i++) {
        float v = sinf(i * 0.18f * spread + pT) + sinf(i * 0.09f - pT * 1.3f) + sinf((i * 0.05f) + pT * 0.7f);
        uint16_t h = (uint16_t)((v + 3.0f) / 6.0f * 65535.0f);
        hsvToRgb(h, 250, 240, bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 17: { // Party Strobe
      static uint8_t stStep = 0;
      stStep = (stStep + 1) % 4;
      if (stStep == 0) {
        uint8_t r, g, b;
        hsvToRgb(random(0, 65535), 210, 255, r, g, b);
        for (int i = 0; i < ledCount; i++) { bufR[i] = r; bufG[i] = g; bufB[i] = b; }
      } else {
        fadeBuffer(150);
      }
      break;
    }
    case 18: { // Cozy Fire
      for (int i = 0; i < ledCount; i++) {
        int cool = random(0, 12);
        heat[i] = (heat[i] > cool) ? heat[i] - cool : 0;
      }
      for (int k = ledCount - 1; k >= 2; k--) heat[k] = (heat[k-1] + heat[k-2] + heat[k-2]) / 3;
      if (random(100) < 70) {
        int s = random(0, max(1, min((int)ledCount, 8)));
        heat[s] = min(255, (int)heat[s] + (int)random(130, 240));
      }
      for (int i = 0; i < ledCount; i++) {
        uint8_t h = heat[i];
        bufR[i] = min(255, h + 35);
        bufG[i] = (uint8_t)((h * h) / 420);
        bufB[i] = (uint8_t)(h / 18);
      }
      break;
    }
    case 19: { // Cyberpunk
      static float cp = 0; cp += 0.08f;
      for (int i = 0; i < ledCount; i++) {
        float t = (sinf(i * 0.22f * spread + cp) + 1.0f) * 0.5f;
        bufR[i] = (uint8_t)(255 * t + 0 * (1.0f - t));
        bufG[i] = (uint8_t)(20 * t + 235 * (1.0f - t));
        bufB[i] = (uint8_t)(165 * t + 255 * (1.0f - t));
      }
      break;
    }
    case 20: { // Matrix
      fadeBuffer(map(intenPct, 5, 100, 70, 28));
      int drops = map(intenPct, 5, 100, 1, 3);
      for (int d = 0; d < drops; d++) {
        if (random(10) < 6) {
          int p = random(0, ledCount);
          bufR[p] = 20; bufG[p] = 255; bufB[p] = 65;
          if (p + 1 < ledCount) { bufR[p+1] = 170; bufG[p+1] = 255; bufB[p+1] = 190; }
        }
      }
      break;
    }
    case 21: { // Lava Lamp
      static float lv = 0; lv += 0.04f;
      for (int i = 0; i < ledCount; i++) {
        float w = (sinf(i * 0.14f * spread + lv) + cosf(i * 0.09f - lv * 0.6f) + 2.0f) * 0.25f;
        hsvToRgb((uint16_t)(w * 11500), 255, (uint8_t)(90 + w * 165), bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 22: { // Glitter
      uint16_t hue = (uint16_t)((uint32_t)(now / 15) % 65536UL);
      uint8_t br, bg, bb;
      hsvToRgb(hue, 180, 120, br, bg, bb);
      fadeBuffer(45);
      for (int i = 0; i < ledCount; i++) {
        bufR[i] = max(bufR[i], (uint8_t)(br / 3));
        bufG[i] = max(bufG[i], (uint8_t)(bg / 3));
        bufB[i] = max(bufB[i], (uint8_t)(bb / 3));
      }
      if (random(10) < map(intenPct, 5, 100, 3, 9)) {
        int p = random(0, ledCount);
        bufR[p] = 255; bufG[p] = 255; bufB[p] = 255;
      }
      break;
    }
    case 23: { // Dual Breathe
      static float db = 0; db += 0.05f;
      float t = (sinf(db) + 1.0f) * 0.5f;
      float lvl = 0.2f + 0.8f * (sinf(db * 2.0f) * 0.5f + 0.5f);
      uint8_t rr = (uint8_t)((colR * (1.0f - t) + colR2 * t) * lvl);
      uint8_t gg = (uint8_t)((colG * (1.0f - t) + colG2 * t) * lvl);
      uint8_t bb = (uint8_t)((colB * (1.0f - t) + colB2 * t) * lvl);
      for (int i = 0; i < ledCount; i++) { bufR[i] = rr; bufG[i] = gg; bufB[i] = bb; }
      break;
    }
    case 24: { // Theater Chase
      static uint8_t th = 0; th = (th + 1) % 3;
      for (int i = 0; i < ledCount; i++) {
        if ((i % 3) == th) { bufR[i] = colR; bufG[i] = colG; bufB[i] = colB; }
        else { bufR[i] = colR2 / 6; bufG[i] = colG2 / 6; bufB[i] = colB2 / 6; }
      }
      break;
    }
    case 25: { // Fireflies
      fadeBuffer(18);
      if (random(12) < map(intenPct, 5, 100, 2, 6)) {
        int p = random(0, ledCount);
        bufR[p] = 255; bufG[p] = 215; bufB[p] = 70;
      }
      break;
    }
    case 26: { // Raindrops
      fadeBuffer(35);
      if (random(10) < map(intenPct, 5, 100, 2, 7)) {
        int p = random(0, ledCount);
        bufR[p] = 60; bufG[p] = 175; bufB[p] = 255;
      }
      break;
    }
    case 27: { // Ping-Pong
      static int pp = 0, pd = 1;
      fadeBuffer(55);
      pp += pd;
      if (pp >= (int)ledCount - 1) { pp = ledCount - 1; pd = -1; }
      else if (pp <= 0) { pp = 0; pd = 1; }
      bufR[pp] = colR; bufG[pp] = colG; bufB[pp] = colB;
      int opp = ledCount - 1 - pp;
      bufR[opp] = colR2; bufG[opp] = colG2; bufB[opp] = colB2;
      break;
    }
    case 28: { // Vaporwave
      static float vp = 0; vp += 0.045f;
      for (int i = 0; i < ledCount; i++) {
        float t = (sinf(i * 0.14f * spread + vp) + 1.0f) * 0.5f;
        bufR[i] = (uint8_t)(255 * (1.0f - t) + 56 * t);
        bufG[i] = (uint8_t)(90 * (1.0f - t) + 190 * t);
        bufB[i] = (uint8_t)(195 * (1.0f - t) + 255 * t);
      }
      break;
    }
    case 29: { // Binary Pulse
      static uint8_t bp = 0; bp++;
      for (int i = 0; i < ledCount; i++) {
        bool hi = (((i >> 1) + (bp >> 1)) & 1) == 0;
        bufR[i] = hi ? colR : 0; bufG[i] = hi ? colG : 0; bufB[i] = hi ? colB : 0;
      }
      break;
    }
    case 30: { // Plasma Ripple
      static float pr = 0; pr += 0.07f;
      float ctr = (ledCount - 1) * 0.5f;
      for (int i = 0; i < ledCount; i++) {
        float d = fabsf(i - ctr) * 0.28f * spread - pr;
        uint16_t h = (uint16_t)((sinf(d) + 1.0f) * 0.5f * 65535.0f);
        hsvToRgb(h, 245, 240, bufR[i], bufG[i], bufB[i]);
      }
      break;
    }
    case 31: { // Police Siren
      static uint8_t sp = 0; sp = (sp + 1) % 8;
      int half = ledCount / 2;
      bool rOn = (sp == 0 || sp == 2);
      bool bOn = (sp == 4 || sp == 6);
      for (int i = 0; i < ledCount; i++) {
        if (i < half) { bufR[i] = rOn ? 255 : 0; bufG[i] = 0; bufB[i] = 0; }
        else { bufR[i] = 0; bufG[i] = 0; bufB[i] = bOn ? 255 : 0; }
      }
      break;
    }
  }
  pushBufferToStrip();
}

// ====================================================================
// REALTIME UDP SYNC (DDP PORT 4048 + WLED UDP PORT 21324)
// ====================================================================
void handleUdpSync() {
  static uint8_t pkt[384];
  unsigned long now = millis();
  if (extUdpMute && lastExtUdpRxMs > 0 && (now - lastExtUdpRxMs > 4000)) {
    extUdpMute = false;
  }

  for (int q = 0; q < 4; q++) {
    int ddpSize = udpDdp.parsePacket();
    if (ddpSize <= 0) break;
    int len = udpDdp.read(pkt, min(ddpSize, (int)sizeof(pkt)));
    if (len >= 10 && (pkt[0] & 0xC0) == 0x40) {
      lastExtUdpRxMs = now;
      if (extUdpMute || (long)(wsStreamMuteUntil - now) > 0) continue;
      uint32_t offset = ((uint32_t)pkt[4] << 24) | ((uint32_t)pkt[5] << 16) | ((uint32_t)pkt[6] << 8) | pkt[7];
      uint16_t dataLen = ((uint16_t)pkt[8] << 8) | pkt[9];
      int startLed = offset / 3, count = min((int)dataLen, len - 10) / 3;
      for (int i = 0; i < count; i++) {
        int idx = startLed + i;
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[10+i*3]; bufG[idx] = pkt[11+i*3]; bufB[idx] = pkt[12+i*3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = now; powerOn = true; dirtyStream = true;
    }
  }

  for (int q = 0; q < 4; q++) {
    int wSize = udpWled.parsePacket();
    if (wSize <= 0) break;
    int len = udpWled.read(pkt, min(wSize, (int)sizeof(pkt)));
    if (len < 5) continue;
    lastExtUdpRxMs = now;
    if (extUdpMute || (long)(wsStreamMuteUntil - now) > 0) continue;
    uint8_t proto = pkt[0];
    if (proto == 2 && len >= 5) {
      int count = min((int)ledCount, (len - 2) / 3);
      for (int i = 0; i < count; i++) { bufR[i] = pkt[2+i*3]; bufG[i] = pkt[3+i*3]; bufB[i] = pkt[4+i*3]; }
      streamingActive = true; extSyncBadge = true; lastStreamMs = now; powerOn = true; dirtyStream = true;
    } else if (proto == 4 && len >= 7) {
      int startIdx = ((uint16_t)pkt[2] << 8) | pkt[3], count = (len - 4) / 3;
      for (int i = 0; i < count; i++) {
        int idx = startIdx + i;
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[4+i*3]; bufG[idx] = pkt[5+i*3]; bufB[idx] = pkt[6+i*3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = now; powerOn = true; dirtyStream = true;
    } else if (proto == 1 && len >= 6) {
      for (int p = 2; p + 3 < len; p += 4) {
        int idx = pkt[p];
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[p+1]; bufG[idx] = pkt[p+2]; bufB[idx] = pkt[p+3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = now; powerOn = true; dirtyStream = true;
    }
  }
}

// ====================================================================
// NTP CLOCK & DAILY AUTOMATIONS
// ====================================================================
String getClockStr() {
  struct tm t;
  if (!getLocalTime(&t)) return "";
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  return String(buf);
}

void checkClockAutomations() {
  struct tm t;
  if (!getLocalTime(&t)) return;
  int minOfDay = t.tm_hour * 60 + t.tm_min;
  if (minOfDay == lastAutoMinute) return;
  lastAutoMinute = minOfDay;

  if (srEn) {
    int wakeMin = (int)srH * 60 + (int)srM;
    int rampStart = (wakeMin - (int)srDur + 1440) % 1440;
    if (minOfDay == rampStart && !srActive) {
      clearStreamForLocalUi();
      srActive = true; srStartMs = millis(); powerOn = true; dirtyRender = true; markDirty();
    }
  }
  if (schEn) {
    int onMin = (int)schOnH * 60 + (int)schOnM, offMin = (int)schOffH * 60 + (int)schOffM;
    if (minOfDay == onMin) {
      clearStreamForLocalUi();
      powerOn = true; srActive = false; dirtyRender = true; markDirty();
    } else if (minOfDay == offMin) {
      clearStreamForLocalUi();
      powerOn = false; srActive = false; playlistOn = false; dirtyRender = true; markDirty();
    }
  }
}

// ====================================================================
// PERSISTENCE (userdata flash sector)
// ====================================================================
void loadSettings() {
  if (prefs.begin("c3light", true)) {
    powerOn      = prefs.getBool("on", true);
    briPct       = constrain(prefs.getUChar("bri", 70), 2, 100);
    speedPct     = constrain(prefs.getUChar("spd", 50), 5, 100);
    intenPct     = constrain(prefs.getUChar("int", 50), 5, 100);
    satPct       = constrain(prefs.getUChar("sat", 100), 0, 100);
    gammaOn      = prefs.getBool("gam", true);
    activeFx     = constrain(prefs.getUChar("fx", 0), 0, NUM_SCENES - 1);
    colR         = prefs.getUChar("r", 255); colG = prefs.getUChar("g", 180); colB = prefs.getUChar("b", 84);
    colR2        = prefs.getUChar("r2", 59); colG2 = prefs.getUChar("g2", 130); colB2 = prefs.getUChar("b2", 246);
    reverseDir   = prefs.getBool("rev", false);
    mirrorCenter = prefs.getBool("mir", false);
    zonesOn      = prefs.getBool("zn", false);
    paintOn      = prefs.getBool("pt", false);
    ledCount     = constrain(prefs.getUShort("cnt", DEFAULT_LED_COUNT), 1, MAX_LEDS);
    ledPin       = constrain(prefs.getChar("pin", DEFAULT_LED_PIN), 0, MAX_GPIO_PIN);
    colorOrder   = prefs.getString("ord", "GRB");
    maxMa        = prefs.getUShort("ma", DEFAULT_MAX_MA);
    inputMode    = constrain(prefs.getUChar("inmode", DEFAULT_INPUT_MODE), 1, 2);
    inputBtnPin  = constrain(prefs.getChar("btnpin", BTN1_PIN), 0, MAX_GPIO_PIN);
    int8_t b2Raw = prefs.getChar("btn2p2", BTN2_PIN);
    btn2Pin      = (b2Raw < 0) ? -1 : constrain(b2Raw, 0, MAX_GPIO_PIN);
    btn1S        = constrain(prefs.getUChar("b1s", 1), 0, 17);
    btn1D        = constrain(prefs.getUChar("b1d", 3), 0, 17);
    btn1L        = constrain(prefs.getUChar("b1l", 6), 0, 17);
    btn2S        = constrain(prefs.getUChar("b2s", 2), 0, 17);
    btn2D        = constrain(prefs.getUChar("b2d", 4), 0, 17);
    btn2L        = constrain(prefs.getUChar("b2l", 7), 0, 17);
    btnCombo     = constrain(prefs.getUChar("bcmb", 13), 0, 17);
    monStart     = constrain(prefs.getUShort("monS", 1), 1, ledCount);
    monEnd       = constrain(prefs.getUShort("monE", ledCount), monStart, ledCount);
    monFlip      = prefs.getBool("monFlp", false);
    ambZones     = constrain(prefs.getUChar("ambZ", 3), 1, 3);
    ambBgMode    = constrain(prefs.getUChar("ambBgM", 0), 0, 2);
    ambBgR       = prefs.getUChar("ambBgR", 255);
    ambBgG       = prefs.getUChar("ambBgG", 165);
    ambBgB       = prefs.getUChar("ambBgB", 80);
    ambBgBri     = constrain(prefs.getUChar("ambBgBri", 75), 0, 100);
    ambSmooth    = constrain(prefs.getUChar("ambSm", 45), 0, 95);
    ambBoost     = constrain(prefs.getUChar("ambBst", 135), 100, 220);
    ambAlways    = constrain(prefs.getUChar("ambAlw", 0), 0, 1);
    splitWallFx  = constrain(prefs.getUChar("swfx", 0), 0, 1);
    ambCrop      = prefs.getBool("acrop", true);
    int32_t favRaw = prefs.getLong("favm", (int32_t)favMask);
    favMask      = (uint32_t)favRaw;
    batMode      = constrain(prefs.getUChar("bmode", 0), 0, 1);
    uint16_t bsM = prefs.getUShort("bscl", 2000);
    batScale     = constrain((float)bsM / 1000.0f, 0.5f, 5.0f);
    batCapMah    = constrain(prefs.getUShort("bcap", 1000), 100, 20000);
    calR         = constrain(prefs.getUChar("calr", 100), 50, 100);
    calG         = constrain(prefs.getUChar("calg", 100), 50, 100);
    calB         = constrain(prefs.getUChar("calb", 100), 50, 100);
    tzOffsetSec  = prefs.getLong("tz", DEFAULT_TZ_OFFSET);
    customSsid   = prefs.getString("ssid", "");
    customPass   = prefs.getString("pass", "");

    srEn = prefs.getBool("sren", false); srH = prefs.getUChar("srh", 7); srM = prefs.getUChar("srm", 0); srDur = prefs.getUChar("srd", 15);
    schEn = prefs.getBool("schen", false);
    schOnH = prefs.getUChar("sonh", 18); schOnM = prefs.getUChar("sonm", 30);
    schOffH = prefs.getUChar("soffh", 23); schOffM = prefs.getUChar("soffm", 30);

    if (prefs.getBytesLength("zones") == sizeof(zones)) prefs.getBytes("zones", zones, sizeof(zones));
    if (prefs.getBytesLength("presets") == sizeof(presets)) prefs.getBytes("presets", presets, sizeof(presets));
    size_t pBytes = prefs.getBytesLength("paint");
    if (pBytes > 0 && pBytes <= sizeof(paintBuf)) prefs.getBytes("paint", paintBuf, pBytes);
    prefs.end();
  }
}

void markDirty() { nvsDirty = true; lastChangeMs = millis(); }

void flushNvsNow() {
  nvsDirty = false;
  if (prefs.begin("c3light", false)) {
    prefs.putBool("on", powerOn); prefs.putUChar("bri", briPct);
    prefs.putUChar("spd", speedPct); prefs.putUChar("int", intenPct);
    prefs.putUChar("sat", satPct); prefs.putBool("gam", gammaOn);
    prefs.putUChar("fx", activeFx);
    prefs.putUChar("r", colR); prefs.putUChar("g", colG); prefs.putUChar("b", colB);
    prefs.putUChar("r2", colR2); prefs.putUChar("g2", colG2); prefs.putUChar("b2", colB2);
    prefs.putBool("rev", reverseDir); prefs.putBool("mir", mirrorCenter);
    prefs.putBool("zn", zonesOn); prefs.putBool("pt", paintOn);
    prefs.putUShort("cnt", ledCount); prefs.putChar("pin", ledPin);
    prefs.putString("ord", colorOrder); prefs.putUShort("ma", maxMa);
    prefs.putUChar("inmode", inputMode); prefs.putChar("btnpin", inputBtnPin);
    prefs.putChar("btn2p2", btn2Pin);
    prefs.putUChar("b1s", btn1S); prefs.putUChar("b1d", btn1D); prefs.putUChar("b1l", btn1L);
    prefs.putUChar("b2s", btn2S); prefs.putUChar("b2d", btn2D); prefs.putUChar("b2l", btn2L);
    prefs.putUChar("bcmb", btnCombo);
    prefs.putUShort("monS", monStart); prefs.putUShort("monE", monEnd); prefs.putBool("monFlp", monFlip);
    prefs.putUChar("ambZ", ambZones); prefs.putUChar("ambBgM", ambBgMode);
    prefs.putUChar("ambBgR", ambBgR); prefs.putUChar("ambBgG", ambBgG); prefs.putUChar("ambBgB", ambBgB);
    prefs.putUChar("ambBgBri", ambBgBri); prefs.putUChar("ambSm", ambSmooth);
    prefs.putUChar("ambBst", ambBoost); prefs.putUChar("ambAlw", ambAlways);
    prefs.putUChar("swfx", splitWallFx); prefs.putBool("acrop", ambCrop);
    prefs.putLong("favm", (int32_t)favMask);
    prefs.putUChar("bmode", batMode);
    prefs.putUShort("bscl", (uint16_t)constrain((int)(batScale * 1000.0f + 0.5f), 500, 5000));
    prefs.putUShort("bcap", batCapMah);
    prefs.putUChar("calr", calR); prefs.putUChar("calg", calG); prefs.putUChar("calb", calB);
    prefs.putLong("tz", tzOffsetSec);
    prefs.putString("ssid", customSsid); prefs.putString("pass", customPass);
    prefs.putBool("sren", srEn); prefs.putUChar("srh", srH); prefs.putUChar("srm", srM); prefs.putUChar("srd", srDur);
    prefs.putBool("schen", schEn);
    prefs.putUChar("sonh", schOnH); prefs.putUChar("sonm", schOnM);
    prefs.putUChar("soffh", schOffH); prefs.putUChar("soffm", schOffM);
    prefs.putBytes("zones", zones, sizeof(zones));
    prefs.putBytes("presets", presets, sizeof(presets));
    prefs.end();
  }
}

void flushNvsIfNeeded() {
  if (nvsDirty && millis() - lastChangeMs >= 1500) {
    flushNvsNow();
  }
}

// ====================================================================
// WLED JSON & WEBSOCKET HANDLERS
// ====================================================================
int findJsonValPos(const String& body, const String& key) {
  int k = body.indexOf("\"" + key + "\"");
  if (k < 0) return -1;
  int colon = body.indexOf(':', k);
  if (colon < 0) return -1;
  int pos = colon + 1;
  while (pos < (int)body.length() && (body[pos] == ' ' || body[pos] == '\t' || body[pos] == '\n')) pos++;
  return pos;
}

void applyWledJson(const String& body) {
  bool changed = false;
  bool takeControl = false;
  int pOn = findJsonValPos(body, "on");
  if (pOn >= 0) {
    if (body.startsWith("true", pOn) || body[pOn] == '1') { powerOn = true; takeControl = true; changed = true; }
    else if (body.startsWith("false", pOn) || body[pOn] == '0') { powerOn = false; takeControl = true; changed = true; }
  }
  int pBri = findJsonValPos(body, "bri");
  if (pBri >= 0) {
    briPct = constrain(map(constrain(body.substring(pBri).toInt(), 0, 255), 0, 255, 2, 100), 2, 100);
    changed = true;
  }
  int pSx = findJsonValPos(body, "sx");
  if (pSx >= 0) {
    speedPct = constrain(map(constrain(body.substring(pSx).toInt(), 0, 255), 0, 255, 5, 100), 5, 100);
    changed = true;
  }
  int pIx = findJsonValPos(body, "ix");
  if (pIx >= 0) {
    intenPct = constrain(map(constrain(body.substring(pIx).toInt(), 0, 255), 0, 255, 5, 100), 5, 100);
    changed = true;
  }
  int pFx = findJsonValPos(body, "fx");
  if (pFx >= 0) {
    activeFx = constrain(body.substring(pFx).toInt(), 0, NUM_SCENES - 1);
    zonesOn = false; paintOn = false; takeControl = true; changed = true;
  }
  int pPs = findJsonValPos(body, "ps");
  if (pPs >= 0) {
    int pid = body.substring(pPs).toInt();
    if (pid >= 1 && pid <= NUM_PRESETS) { applyPreset(pid - 1); changed = true; }
  }
  int pCol = findJsonValPos(body, "col");
  if (pCol >= 0) {
    int br = body.indexOf('[', pCol + 1);
    if (br >= 0) {
      int c1 = body.indexOf(',', br), c2 = body.indexOf(',', c1 + 1);
      if (c1 > br && c2 > c1) {
        colR = constrain(body.substring(br+1, c1).toInt(), 0, 255);
        colG = constrain(body.substring(c1+1, c2).toInt(), 0, 255);
        colB = constrain(body.substring(c2+1).toInt(), 0, 255);
        zonesOn = false; paintOn = false; takeControl = true; changed = true;
      }
    }
  }
  if (takeControl) { clearStreamForLocalUi(); srActive = false; pomoMode = 0; }
  if (changed) { dirtyRender = true; markDirty(); }
}

void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  (void)num;
  unsigned long now = millis();
  if (type == WStype_BIN && length >= 4) {
    if (payload[0] == 0xAA) {
      if ((long)(wsStreamMuteUntil - now) > 0) return;
      streamingActive = true; extSyncBadge = false;
      if (lastExtUdpRxMs > 0 && (now - lastExtUdpRxMs < 4000)) extUdpMute = true;
      lastStreamMs = now; powerOn = true;
      int pxCount = min((int)ledCount, (int)((length - 1) / 3));
      for (int i = 0; i < pxCount; i++) {
        bufR[i] = payload[1+i*3]; bufG[i] = payload[2+i*3]; bufB[i] = payload[3+i*3];
      }
      dirtyStream = true;
    } else if (payload[0] == 0xAB) {
      clearStreamForLocalUi();
      paintOn = true; zonesOn = false; powerOn = true;
      int pxCount = min((int)ledCount, (int)((length - 1) / 3));
      memcpy(paintBuf, payload + 1, pxCount * 3);
      dirtyRender = true; markDirty();
    }
  } else if (type == WStype_TEXT && payload && length > 0) {
    String txt;
    txt.reserve(length + 1);
    for (size_t i = 0; i < length; i++) txt += (char)payload[i];
    if (txt.indexOf("streamStart") >= 0) {
      wsStreamMuteUntil = 0;
      extUdpMute = false;
    } else {
      applyWledJson(txt);
    }
  }
}

// ====================================================================
// JSON STATUS & HTTP HANDLERS
// ====================================================================
String statusJson() {
  String ssidStr = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : String(AP_SSID);
  ssidStr.replace("\\", "\\\\");
  ssidStr.replace("\"", "\\\"");
  long remSec = (timerEndMs > millis()) ? (long)((timerEndMs - millis()) / 1000) : 0;
  long pomoRemSec = (pomoMode > 0 && pomoEndMs > millis()) ? (long)((pomoEndMs - millis()) / 1000) : 0;

  String json; json.reserve(1536);
  json = "{";
  json += "\"on\":" + String(powerOn ? "true" : "false") + ",";
  json += "\"bri\":" + String(briPct) + ",\"spd\":" + String(speedPct) + ",\"inten\":" + String(intenPct) + ",\"sat\":" + String(satPct) + ",\"gam\":" + String(gammaOn ? "true" : "false") + ",\"fx\":" + String(activeFx) + ",";
  json += "\"r\":" + String(colR) + ",\"g\":" + String(colG) + ",\"b\":" + String(colB) + ",";
  json += "\"r2\":" + String(colR2) + ",\"g2\":" + String(colG2) + ",\"b2\":" + String(colB2) + ",";
  json += "\"rev\":" + String(reverseDir ? "true" : "false") + ",\"mir\":" + String(mirrorCenter ? "true" : "false") + ",";
  json += "\"zonesOn\":" + String(zonesOn ? "true" : "false") + ",\"paintOn\":" + String(paintOn ? "true" : "false") + ",\"playlist\":" + String(playlistOn ? "true" : "false") + ",";
  json += "\"z\":[";
  for (int i = 0; i < 3; i++) {
    json += "{\"en\":" + String(zones[i].en ? "true" : "false") + ",\"r\":" + String(zones[i].r) + ",\"g\":" + String(zones[i].g) + ",\"b\":" + String(zones[i].b) + "}";
    if (i < 2) json += ",";
  }
  json += "],\"presets\":[";
  for (int i = 0; i < NUM_PRESETS; i++) {
    json += "{\"fx\":" + String(presets[i].fx) + ",\"r\":" + String(presets[i].r) + ",\"g\":" + String(presets[i].g) + ",\"b\":" + String(presets[i].b) + "}";
    if (i < NUM_PRESETS - 1) json += ",";
  }
  json += "],\"count\":" + String(ledCount) + ",\"pin\":" + String(ledPin) + ",\"order\":\"" + colorOrder + "\",";
  json += "\"maxMa\":" + String(maxMa) + ",\"tz\":" + String(tzOffsetSec / 3600.0f, 1) + ",";
  json += "\"timerRem\":" + String(remSec) + ",\"pomoMode\":" + String(pomoMode) + ",\"pomoRem\":" + String(pomoRemSec) + ",";
  bool extRx = (lastExtUdpRxMs > 0 && (millis() - lastExtUdpRxMs < 4000));
  bool wsStream = (streamingActive && !extSyncBadge);
  json += "\"extSync\":" + String(extSyncBadge ? "true" : "false") + ",\"extRx\":" + String(extRx ? "true" : "false") + ",\"extMute\":" + String(extUdpMute ? "true" : "false") + ",\"wsStream\":" + String(wsStream ? "true" : "false") + ",\"timeStr\":\"" + getClockStr() + "\",";
  json += "\"monS\":" + String(monStart) + ",\"monE\":" + String(monEnd) + ",\"monFlip\":" + String(monFlip ? "true" : "false") + ",";
  json += "\"ambZ\":" + String(ambZones) + ",\"ambBgM\":" + String(ambBgMode) + ",\"ambBgR\":" + String(ambBgR) + ",\"ambBgG\":" + String(ambBgG) + ",\"ambBgB\":" + String(ambBgB) + ",\"ambBgBri\":" + String(ambBgBri) + ",";
  json += "\"ambSm\":" + String(ambSmooth) + ",\"ambBst\":" + String(ambBoost) + ",\"ambAlw\":" + String(ambAlways) + ",\"swFx\":" + String(splitWallFx) + ",\"ambCrop\":" + String(ambCrop ? "true" : "false") + ",";
  json += "\"favMask\":" + String(favMask) + ",";
  batLoadMa = calcBatLoadMa();
  batRemMin = calcBatRemMin(batLoadMa);
  json += "\"batOk\":" + String(batOk ? "true" : "false") + ",\"batRaw\":" + String(batRaw) + ",\"batMv\":" + String(batMv) + ",\"batPct\":" + String(batPct) + ",\"batLow\":" + String(batLow ? "true" : "false") + ",\"batMode\":" + String(batMode) + ",\"batScale\":" + String(batScale, 3) + ",\"batCapMah\":" + String(batCapMah) + ",\"batLoadMa\":" + String(batLoadMa) + ",\"batRemMin\":" + String(batRemMin) + ",";
  json += "\"calR\":" + String(calR) + ",\"calG\":" + String(calG) + ",\"calB\":" + String(calB) + ",";
  uint32_t freeHeap = lt_heap_get_free();
  uint32_t minHeap  = lt_heap_get_min_free();
  uint32_t totalRam = lt_heap_get_size();
  if (totalRam < freeHeap || totalRam == 0) totalRam = 262144;
  uint32_t flashSz  = lt_flash_get_size();
  if (flashSz == 0) flashSz = 2097152;
  uint8_t cpuMhz    = lt_cpu_get_freq_mhz();
  if (cpuMhz == 0) cpuMhz = 120;
  String mac = WiFi.macAddress();
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",\"estMa\":" + String(lastEstMa) + ",\"uptime\":" + String(millis() / 1000) + ",";
  json += "\"freeHeap\":" + String(freeHeap) + ",\"minHeap\":" + String(minHeap) + ",\"totalRam\":" + String(totalRam) + ",";
  json += "\"flashTotal\":" + String(flashSz) + ",\"appLimit\":1083136,\"appUsed\":625000,\"cpuMhz\":" + String(cpuMhz) + ",";
  json += "\"loopHz\":" + String(loopHz) + ",\"renderUs\":" + String(renderUs) + ",\"chip\":\"BK7231T\",";
  json += "\"ip\":\"" + ipStr(WiFi.localIP()) + "\",\"mac\":\"" + mac + "\",";
  json += "\"srEn\":" + String(srEn ? "true" : "false") + ",\"srH\":" + String(srH) + ",\"srM\":" + String(srM) + ",\"srDur\":" + String(srDur) + ",";
  json += "\"schEn\":" + String(schEn ? "true" : "false") + ",\"schOnH\":" + String(schOnH) + ",\"schOnM\":" + String(schOnM) + ",";
  json += "\"schOffH\":" + String(schOffH) + ",\"schOffM\":" + String(schOffM) + ",";
  json += "\"inMode\":" + String(inputMode) + ",\"btnPin\":" + String(inputBtnPin) + ",\"btn2Pin\":" + String(btn2Pin) + ",";
  json += "\"b1s\":" + String(btn1S) + ",\"b1d\":" + String(btn1D) + ",\"b1l\":" + String(btn1L) + ",";
  json += "\"b2s\":" + String(btn2S) + ",\"b2d\":" + String(btn2D) + ",\"b2l\":" + String(btn2L) + ",\"bcmb\":" + String(btnCombo) + ",";
  json += "\"ssid\":\"" + ssidStr + "\"}";
  return json;
}

String wledStateJson() {
  uint8_t b255 = map(briPct, 2, 100, 5, 255);
  String j = "{\"on\":" + String(powerOn ? "true" : "false") + ",\"bri\":" + String(b255) + ",\"ps\":-1,\"mainseg\":0,";
  j += "\"seg\":[{\"id\":0,\"start\":0,\"stop\":" + String(ledCount) + ",\"len\":" + String(ledCount) + ",\"on\":" + String(powerOn ? "true" : "false") + ",";
  j += "\"bri\":255,\"col\":[[" + String(colR) + "," + String(colG) + "," + String(colB) + "],[" + String(colR2) + "," + String(colG2) + "," + String(colB2) + "]],";
  j += "\"fx\":" + String(activeFx) + ",\"sx\":" + String(map(speedPct,5,100,0,255)) + ",\"ix\":" + String(map(intenPct,5,100,0,255)) + "}]}";
  return j;
}

String wledInfoJson() {
  String mac = WiFi.macAddress(); mac.replace(":", ""); mac.toLowerCase();
  return "{\"ver\":\"0.14.0\",\"vid\":2401010,\"name\":\"Chaos Light\",\"arch\":\"bk7231t\",\"udpport\":21324,"
         "\"leds\":{\"count\":" + String(ledCount) + ",\"fps\":50,\"maxpwr\":" + String(maxMa) + ",\"maxseg\":1,\"seglc\":[1]},"
         "\"fxcount\":" + String(NUM_SCENES) + ",\"palcount\":1,\"mac\":\"" + mac + "\",\"ip\":\"" + ipStr(WiFi.localIP()) + "\"}";
}

void handleRoot() {
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html", (const char*)web_ui_gz, web_ui_gz_len);
}

void handleManifest() {
  server.send(200, "application/manifest+json",
    "{\"name\":\"Chaos Light\",\"short_name\":\"Chaos Light\",\"start_url\":\"/\","
    "\"display\":\"standalone\",\"background_color\":\"#080a0f\",\"theme_color\":\"#080a0f\"}");
}

void handleSet() {
  bool stopStream = server.hasArg("on") || server.hasArg("fx") || server.hasArg("r") ||
                    server.hasArg("g") || server.hasArg("b") || server.hasArg("zn") ||
                    server.hasArg("pt") || server.hasArg("pl");
  if (stopStream) { clearStreamForLocalUi(); srActive = false; }
  if (server.hasArg("on"))  powerOn      = (server.arg("on").toInt() != 0);
  if (server.hasArg("bri")) briPct       = constrain(server.arg("bri").toInt(), 2, 100);
  if (server.hasArg("spd")) speedPct     = constrain(server.arg("spd").toInt(), 5, 100);
  if (server.hasArg("int")) intenPct     = constrain(server.arg("int").toInt(), 5, 100);
  if (server.hasArg("sat")) satPct       = constrain(server.arg("sat").toInt(), 0, 100);
  if (server.hasArg("gam")) gammaOn      = (server.arg("gam").toInt() != 0);
  if (server.hasArg("fx"))  { activeFx   = constrain(server.arg("fx").toInt(), 0, NUM_SCENES - 1); zonesOn = false; paintOn = false; }
  if (server.hasArg("r"))   colR         = constrain(server.arg("r").toInt(), 0, 255);
  if (server.hasArg("g"))   colG         = constrain(server.arg("g").toInt(), 0, 255);
  if (server.hasArg("b"))   colB         = constrain(server.arg("b").toInt(), 0, 255);
  if (server.hasArg("r2"))  colR2        = constrain(server.arg("r2").toInt(), 0, 255);
  if (server.hasArg("g2"))  colG2        = constrain(server.arg("g2").toInt(), 0, 255);
  if (server.hasArg("b2"))  colB2        = constrain(server.arg("b2").toInt(), 0, 255);
  if (server.hasArg("rev")) reverseDir   = (server.arg("rev").toInt() != 0);
  if (server.hasArg("mir")) mirrorCenter = (server.arg("mir").toInt() != 0);
  if (server.hasArg("zn"))  zonesOn      = (server.arg("zn").toInt() != 0);
  if (server.hasArg("pt"))  paintOn      = (server.arg("pt").toInt() != 0);
  if (server.hasArg("pl")) { playlistOn  = (server.arg("pl").toInt() != 0); lastPlaylistMs = millis(); }
  if (server.hasArg("fav")) {
    int fid = constrain(server.arg("fav").toInt(), 0, NUM_SCENES - 1);
    favMask ^= (1UL << fid);
  }
  dirtyRender = true; markDirty();
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleNotify() {
  uint8_t nr = server.hasArg("r") ? constrain(server.arg("r").toInt(), 0, 255) : 56;
  uint8_t ng = server.hasArg("g") ? constrain(server.arg("g").toInt(), 0, 255) : 225;
  uint8_t nb = server.hasArg("b") ? constrain(server.arg("b").toInt(), 0, 255) : 130;
  uint16_t ms = server.hasArg("ms") ? constrain(server.arg("ms").toInt(), 200, 3000) : 750;
  uint8_t kind = (server.hasArg("all") && server.arg("all").toInt() != 0) ? 3 : 2;
  triggerStripFeedback(kind, 100, nr, ng, nb, ms);
  server.send(200, "application/json", "{\"ok\":true}");
}

void handlePaint() {
  String body = server.arg("plain");
  bool doSave = body.startsWith("SAVE:");
  if (doSave) body = body.substring(5);

  int idx = 0, pos = 0;
  while (pos < (int)body.length() && idx < ledCount) {
    int comma = body.indexOf(',', pos);
    String tok = (comma >= 0) ? body.substring(pos, comma) : body.substring(pos);
    if (tok.length() >= 6) {
      long rgb = strtol(tok.c_str(), nullptr, 16);
      paintBuf[idx*3]   = (rgb >> 16) & 0xFF;
      paintBuf[idx*3+1] = (rgb >> 8) & 0xFF;
      paintBuf[idx*3+2] = rgb & 0xFF;
    }
    idx++;
    if (comma < 0) break;
    pos = comma + 1;
  }
  clearStreamForLocalUi();
  paintOn = true; zonesOn = false; powerOn = true;
  dirtyRender = true; markDirty();

  if (doSave && prefs.begin("c3light", false)) {
    prefs.putBytes("paint", paintBuf, ledCount * 3);
    prefs.end();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleZone() {
  int id = constrain(server.arg("id").toInt(), 0, 2);
  clearStreamForLocalUi();
  zonesOn = true; paintOn = false; powerOn = true; playlistOn = false;
  if (server.hasArg("en")) zones[id].en = (server.arg("en").toInt() != 0);
  if (server.hasArg("r"))  zones[id].r  = constrain(server.arg("r").toInt(), 0, 255);
  if (server.hasArg("g"))  zones[id].g  = constrain(server.arg("g").toInt(), 0, 255);
  if (server.hasArg("b"))  zones[id].b  = constrain(server.arg("b").toInt(), 0, 255);
  dirtyRender = true; markDirty();
  server.send(200, "application/json", "{\"ok\":true}");
}

void handlePreset() {
  String act = server.arg("act");
  int id = constrain(server.arg("id").toInt(), 0, NUM_PRESETS - 1);
  if (act == "save") {
    presets[id] = { activeFx, briPct, speedPct, intenPct, colR, colG, colB, colR2, colG2, colB2, mirrorCenter, reverseDir };
  } else {
    playlistOn = false; applyPreset(id);
  }
  markDirty();
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleTimer() {
  int mins = constrain(server.arg("min").toInt(), 0, 180);
  if (mins == 0) { timerEndMs = 0; timerTotalMs = 0; }
  else { timerTotalMs = (unsigned long)mins * 60000UL; timerEndMs = millis() + timerTotalMs; powerOn = true; dirtyRender = true; }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handlePomo() {
  bool en = server.arg("en").toInt() != 0;
  if (en) { pomoMode = 1; pomoEndMs = millis() + 25UL * 60000UL; powerOn = true; }
  else { pomoMode = 0; pomoEndMs = 0; dirtyRender = true; }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleAuto() {
  if (server.hasArg("srEn"))  srEn   = (server.arg("srEn").toInt() != 0);
  if (server.hasArg("srH"))   srH    = constrain(server.arg("srH").toInt(), 0, 23);
  if (server.hasArg("srM"))   srM    = constrain(server.arg("srM").toInt(), 0, 59);
  if (server.hasArg("srDur")) srDur  = constrain(server.arg("srDur").toInt(), 5, 45);
  if (server.hasArg("schEn")) schEn  = (server.arg("schEn").toInt() != 0);
  if (server.hasArg("onH"))   schOnH = constrain(server.arg("onH").toInt(), 0, 23);
  if (server.hasArg("onM"))   schOnM = constrain(server.arg("onM").toInt(), 0, 59);
  if (server.hasArg("offH"))  schOffH = constrain(server.arg("offH").toInt(), 0, 23);
  if (server.hasArg("offM"))  schOffM = constrain(server.arg("offM").toInt(), 0, 59);
  markDirty();
  server.send(200, "application/json", "{\"ok\":true}");
}

// ====================================================================
// DUAL PUSH BUTTONS (CUSTOMIZABLE VIA WEB PORTAL)
// ====================================================================
void setupButtons() {
  if (inputMode == 2) {
    Serial.println("[BTN] Disabled");
    return;
  }
  if (btn2Pin >= 0 && inputBtnPin == btn2Pin) inputBtnPin = BTN1_PIN;
  pinMode(inputBtnPin, INPUT_PULLUP);
  if (btn2Pin >= 0) {
    pinMode(btn2Pin, INPUT_PULLUP);
    Serial.printf("[BTN] Dual Push Buttons ready (Left=P%d, Right=P%d)\n", inputBtnPin, btn2Pin);
  } else {
    Serial.printf("[BTN] Single Push Button ready (P%d)\n", inputBtnPin);
  }
}

void execButtonAction(uint8_t act, bool isHoldStep) {
  switch (act) {
    case 0: break;
    case 1: // Power ON/OFF
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false;
      powerOn = !powerOn;
      if (powerOn) triggerStripFeedback(2, 100, colR, colG, colB, 420);
      dirtyRender = true; markDirty();
      break;
    case 2: // Next LED Scene
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false;
      powerOn = true; zonesOn = false; paintOn = false; playlistOn = false;
      activeFx = (activeFx + 1) % NUM_SCENES;
      triggerStripFeedback(2, 100, 56, 189, 248, 350);
      dirtyRender = true; markDirty();
      break;
    case 3: // Prev LED Scene
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false;
      powerOn = true; zonesOn = false; paintOn = false; playlistOn = false;
      activeFx = (activeFx + NUM_SCENES - 1) % NUM_SCENES;
      triggerStripFeedback(2, 100, 168, 85, 247, 350);
      dirtyRender = true; markDirty();
      break;
    case 4: // Next Preset (#1-#6)
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false; playlistOn = false;
      applyPreset(presetCursor);
      presetCursor = (presetCursor + 1) % NUM_PRESETS;
      dirtyRender = true; markDirty();
      break;
    case 5: // Prev Preset (#1-#6)
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false; playlistOn = false;
      presetCursor = (presetCursor + NUM_PRESETS - 1) % NUM_PRESETS;
      applyPreset(presetCursor);
      dirtyRender = true; markDirty();
      break;
    case 6: // Smooth Dim Down
    case 7: { // Smooth Brighten Up
      int delta = (act == 7) ? (isHoldStep ? 3 : 15) : (isHoldStep ? -3 : -15);
      clearStreamForLocalUi(); srActive = false;
      if (act == 7 && !powerOn) powerOn = true;
      briPct = (uint8_t)constrain((int)briPct + delta, 2, 100);
      triggerStripFeedback(1, briPct, 255, 245, 225, 650);
      dirtyRender = true; markDirty();
      break;
    }
    case 8: // Speed Up
    case 9: { // Speed Down
      int delta = (act == 8) ? (isHoldStep ? 5 : 15) : (isHoldStep ? -5 : -15);
      speedPct = (uint8_t)constrain((int)speedPct + delta, 5, 100);
      dirtyRender = true; markDirty();
      break;
    }
    case 10: // Toggle Playlist
      if (isHoldStep) break;
      playlistOn = !playlistOn;
      if (playlistOn) { powerOn = true; lastPlaylistMs = millis(); }
      dirtyRender = true; markDirty();
      break;
    case 11: // Toggle Mirror
      if (isHoldStep) break;
      mirrorCenter = !mirrorCenter;
      dirtyRender = true; markDirty();
      break;
    case 12: // Toggle Reverse
      if (isHoldStep) break;
      reverseDir = !reverseDir;
      dirtyRender = true; markDirty();
      break;
    case 13: // Sleep Timer 30m (toggle)
      if (isHoldStep) break;
      if (timerEndMs > 0) { timerEndMs = 0; timerTotalMs = 0; }
      else { timerTotalMs = 30UL * 60000UL; timerEndMs = millis() + timerTotalMs; powerOn = true; }
      dirtyRender = true;
      break;
    case 14: // Pomodoro 25m Toggle
      if (isHoldStep) break;
      if (pomoMode > 0) { pomoMode = 0; pomoEndMs = 0; }
      else { pomoMode = 1; pomoEndMs = millis() + 25UL * 60000UL; powerOn = true; }
      dirtyRender = true;
      break;
    case 15: // Warm White Solid
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false; playlistOn = false;
      zonesOn = false; paintOn = false; powerOn = true; activeFx = 0;
      colR = 255; colG = 180; colB = 84;
      dirtyRender = true; markDirty();
      break;
    case 16: { // Next Favorite Scene
      if (isHoldStep) break;
      clearStreamForLocalUi(); srActive = false; playlistOn = false;
      zonesOn = false; paintOn = false; powerOn = true;
      for (int step = 1; step <= NUM_SCENES; step++) {
        uint8_t cand = (activeFx + step) % NUM_SCENES;
        if (favMask & (1UL << cand)) { activeFx = cand; break; }
      }
      triggerStripFeedback(2, 100, 250, 204, 21, 380);
      dirtyRender = true; markDirty();
      break;
    }
    case 17: // Toggle Split Mode
      if (isHoldStep) break;
      ambAlways = (ambAlways == 1) ? 0 : 1;
      triggerStripFeedback(2, 100, ambAlways ? 34 : 148, ambAlways ? 197 : 163, ambAlways ? 94 : 184, 420);
      dirtyRender = true; markDirty();
      break;
  }
}

void handleButtons() {
  if (inputMode == 2) return;
  unsigned long now = millis();

  struct BtnTracker {
    bool lastRaw = false, state = false, longFired = false;
    unsigned long debMs = 0, pressMs = 0, relMs = 0, holdTickMs = 0;
    uint8_t taps = 0;
  };
  static BtnTracker btns[2];
  static bool comboFired = false;

  int8_t pins[2]  = { inputBtnPin, btn2Pin };
  uint8_t actS[2] = { btn1S, btn2S };
  uint8_t actD[2] = { btn1D, btn2D };
  uint8_t actL[2] = { btn1L, btn2L };

  // 1. Debounce both physical buttons (active LOW to GND)
  for (int i = 0; i < 2; i++) {
    if (pins[i] < 0) continue;
    BtnTracker& b = btns[i];
    bool raw = (digitalRead(pins[i]) == LOW);
    if (raw != b.lastRaw) { b.lastRaw = raw; b.debMs = now; }
    if ((now - b.debMs) > 35 && raw != b.state) {
      b.state = raw;
      if (b.state) {
        b.pressMs = now;
        b.longFired = false;
      } else if (!b.longFired && !comboFired) {
        b.taps++;
        b.relMs = now;
      } else {
        b.taps = 0;
      }
    }
  }

  // 2. Simultaneous Combo (Left + Right together)
  if (btn2Pin >= 0) {
    if (btns[0].state && btns[1].state && !comboFired &&
        (now - btns[0].pressMs < 380) && (now - btns[1].pressMs < 380)) {
      comboFired = true;
      btns[0].taps = btns[1].taps = 0;
      btns[0].longFired = btns[1].longFired = true;
      execButtonAction(btnCombo, false);
    } else if (!btns[0].state && !btns[1].state) {
      comboFired = false;
    }
  }

  // 3. Process Holds & Multi-Taps per active button
  for (int i = 0; i < 2; i++) {
    if (pins[i] < 0) continue;
    BtnTracker& b = btns[i];
    if (b.state && !comboFired) {
      uint8_t hAct = actL[i];
      if (!b.longFired && (now - b.pressMs >= 450)) {
        b.longFired = true;
        b.taps = 0;
        b.holdTickMs = now;
        execButtonAction(hAct, (hAct >= 6 && hAct <= 9));
      } else if (b.longFired) {
        if ((hAct == 6 || hAct == 7) && (now - b.holdTickMs >= 55)) {
          b.holdTickMs = now;
          execButtonAction(hAct, true);
        } else if ((hAct == 8 || hAct == 9) && (now - b.holdTickMs >= 180)) {
          b.holdTickMs = now;
          execButtonAction(hAct, true);
        } else if ((hAct == 2 || hAct == 3 || hAct == 4 || hAct == 5) && (now - b.holdTickMs >= 650)) {
          b.holdTickMs = now;
          execButtonAction(hAct, false);
        }
      }
    }

    bool instantSingle = (b.taps == 1 && !b.state && actD[i] == 0);
    if (b.taps > 0 && !b.state && (instantSingle || (now - b.relMs >= 290))) {
      uint8_t taps = b.taps;
      b.taps = 0;
      if (taps == 1) execButtonAction(actS[i], false);
      else if (taps == 2) execButtonAction(actD[i], false);
      else if (taps == 3) {
        clearStreamForLocalUi(); srActive = false; powerOn = true;
        briPct = (briPct < 25) ? 25 : ((briPct < 50) ? 50 : ((briPct < 75) ? 75 : ((briPct < 100) ? 100 : 25)));
        triggerStripFeedback(1, briPct, 255, 245, 225, 650);
        dirtyRender = true; markDirty();
      } else {
        execButtonAction(4, false); // 4x tap -> Next Preset
      }
    }
  }
}

void handleCfg() {
  bool reinit = false;
  if (server.hasArg("count")) {
    uint16_t nc = constrain(server.arg("count").toInt(), 1, MAX_LEDS);
    if (nc != ledCount) { ledCount = nc; reinit = true; }
  }
  if (server.hasArg("pin")) {
    ledPin = DEFAULT_LED_PIN; // Hardware SPI MOSI on BK7231T is fixed to P16
  }
  if (server.hasArg("order")) {
    String no = server.arg("order"); no.toUpperCase();
    bool validOrd = (no == "RGB" || no == "GRB" || no == "BRG" || no == "GBR" || no == "RBG" || no == "BGR");
    if (validOrd && no != colorOrder) { colorOrder = no; reinit = true; }
  }
  if (server.hasArg("ma")) maxMa = constrain(server.arg("ma").toInt(), 0, 5000);

  bool reinitIn = false;
  if (server.hasArg("inMode")) {
    uint8_t nm = constrain(server.arg("inMode").toInt(), 1, 2);
    if (nm != inputMode) { inputMode = nm; reinitIn = true; }
  }
  if (server.hasArg("btnPin")) {
    int8_t np = constrain(server.arg("btnPin").toInt(), 0, MAX_GPIO_PIN);
    if (np != inputBtnPin) { inputBtnPin = np; reinitIn = true; }
  }
  if (server.hasArg("btn2Pin")) {
    int raw2 = server.arg("btn2Pin").toInt();
    int8_t np2 = (raw2 < 0) ? -1 : constrain(raw2, 0, MAX_GPIO_PIN);
    if (np2 != btn2Pin) { btn2Pin = np2; reinitIn = true; }
  }
  if (server.hasArg("b1s"))  btn1S    = constrain(server.arg("b1s").toInt(), 0, 17);
  if (server.hasArg("b1d"))  btn1D    = constrain(server.arg("b1d").toInt(), 0, 17);
  if (server.hasArg("b1l"))  btn1L    = constrain(server.arg("b1l").toInt(), 0, 17);
  if (server.hasArg("b2s"))  btn2S    = constrain(server.arg("b2s").toInt(), 0, 17);
  if (server.hasArg("b2d"))  btn2D    = constrain(server.arg("b2d").toInt(), 0, 17);
  if (server.hasArg("b2l"))  btn2L    = constrain(server.arg("b2l").toInt(), 0, 17);
  if (server.hasArg("bcmb")) btnCombo = constrain(server.arg("bcmb").toInt(), 0, 17);
  if (reinitIn) setupButtons();

  if (server.hasArg("monS"))     monStart    = constrain(server.arg("monS").toInt(), 1, MAX_LEDS);
  if (server.hasArg("monE"))     monEnd      = constrain(server.arg("monE").toInt(), 1, MAX_LEDS);
  monStart = constrain(monStart, (uint16_t)1, ledCount);
  monEnd   = constrain(monEnd, monStart, ledCount);
  if (server.hasArg("monFlip"))  monFlip     = (server.arg("monFlip").toInt() != 0);
  if (server.hasArg("ambZ"))     ambZones    = constrain(server.arg("ambZ").toInt(), 1, 3);
  if (server.hasArg("ambBgM"))   ambBgMode   = constrain(server.arg("ambBgM").toInt(), 0, 2);
  if (server.hasArg("ambBgR"))   ambBgR      = constrain(server.arg("ambBgR").toInt(), 0, 255);
  if (server.hasArg("ambBgG"))   ambBgG      = constrain(server.arg("ambBgG").toInt(), 0, 255);
  if (server.hasArg("ambBgB"))   ambBgB      = constrain(server.arg("ambBgB").toInt(), 0, 255);
  if (server.hasArg("ambBgBri")) ambBgBri    = constrain(server.arg("ambBgBri").toInt(), 0, 100);
  if (server.hasArg("ambSm"))    ambSmooth   = constrain(server.arg("ambSm").toInt(), 0, 95);
  if (server.hasArg("ambBst"))   ambBoost    = constrain(server.arg("ambBst").toInt(), 100, 220);
  if (server.hasArg("ambAlw"))   ambAlways   = constrain(server.arg("ambAlw").toInt(), 0, 1);
  if (server.hasArg("swFx"))     splitWallFx = constrain(server.arg("swFx").toInt(), 0, 1);
  if (server.hasArg("ambCrop"))  ambCrop     = (server.arg("ambCrop").toInt() != 0);
  if (server.hasArg("fav")) {
    int fid = constrain(server.arg("fav").toInt(), 0, NUM_SCENES - 1);
    favMask ^= (1UL << fid);
  }
  if (server.hasArg("batMode")) {
    batMode = constrain(server.arg("batMode").toInt(), 0, 1);
    batMvAvg = 0.0f;
    updateBattery();
  }
  if (server.hasArg("batScale")) {
    batScale = constrain(server.arg("batScale").toFloat(), 0.5f, 5.0f);
    batMvAvg = 0.0f;
    updateBattery();
  }
  if (server.hasArg("batCap")) {
    batCapMah = constrain(server.arg("batCap").toInt(), 100, 20000);
    batLoadMa = calcBatLoadMa();
    batRemMin = calcBatRemMin(batLoadMa);
  }
  if (server.hasArg("calR")) calR = constrain(server.arg("calR").toInt(), 50, 100);
  if (server.hasArg("calG")) calG = constrain(server.arg("calG").toInt(), 50, 100);
  if (server.hasArg("calB")) calB = constrain(server.arg("calB").toInt(), 50, 100);

  if (server.hasArg("tz")) {
    tzOffsetSec = (long)(server.arg("tz").toFloat() * 3600.0f);
    wb3lConfigTime(tzOffsetSec);
  }
  bool deferWifi = false;
  if (server.hasArg("ssid") && server.arg("ssid").length() > 0) {
    customSsid = server.arg("ssid");
    if (server.hasArg("pass") && server.arg("pass").length() > 0) {
      customPass = server.arg("pass");
    }
    deferWifi = true;
  }
  if (reinit) initStrip();
  dirtyRender = true; markDirty();
  server.send(200, "application/json", statusJson());
  if (deferWifi) {
    flushNvsNow();
    pendingWifiAtMs = millis() + 350;
  }
}

// ====================================================================
// MULTI-WIFI & SETUP
// ====================================================================
void tryNextWifi() {
  const char* targetSsid = nullptr;
  const char* targetPass = nullptr;
  int totalSlots = NUM_DEFAULT_WIFI + (customSsid.length() > 0 ? 1 : 0);
  int slot = wifiAttemptIdx % totalSlots;
  wifiAttemptIdx++;

  if (customSsid.length() > 0 && slot == 0) {
    targetSsid = customSsid.c_str(); targetPass = customPass.c_str();
  } else {
    int defIdx = (customSsid.length() > 0) ? (slot - 1) : slot;
    targetSsid = DEFAULT_SSIDS[defIdx]; targetPass = DEFAULT_PASSWORDS[defIdx];
  }
  Serial.printf("[WiFi] Probing %s...\n", targetSsid);
  WiFi.begin(targetSsid, targetPass);
  lastWifiProbeMs = millis();
}

static bool g_mdnsStarted = false;
static bool g_wasWifiConnected = false;

void startMdnsIfReady() {
  if (g_mdnsStarted || WiFi.status() != WL_CONNECTED) return;
  if (MDNS.begin(MDNS_HOST)) {
    MDNS.addService("http", "tcp", 80);
    MDNS.addService("wled", "tcp", 80);
    String mac = WiFi.macAddress(); mac.replace(":", ""); mac.toLowerCase();
    MDNS.addServiceTxt("wled", "tcp", "mac", mac);
    g_mdnsStarted = true;
    Serial.printf("[mDNS] http://%s.local/ ready\n", MDNS_HOST);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Chaos Light Lite (WB3L) ===");

  buildGammaTable();
  loadSettings();
  initStrip();
  setupButtons();
  updateBattery();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setHostname(MDNS_HOST);

  tryNextWifi();
  unsigned long waitStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - waitStart < 12000) {
    delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    g_wasWifiConnected = true;
    Serial.printf("[WiFi] Connected to %s -> http://%s/\n", WiFi.SSID().c_str(), ipStr(WiFi.localIP()).c_str());
    startMdnsIfReady();
    wb3lConfigTime(tzOffsetSec);
  } else {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 4);
    Serial.printf("[WiFi] Fallback SoftAP ready at http://%s/\n", ipStr(WiFi.softAPIP()).c_str());
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/manifest.json", HTTP_GET, handleManifest);
  server.on("/update", HTTP_GET, []() {
    server.send(200, "text/html",
      "<!doctype html><html><body style='font-family:sans-serif;background:#111;color:#eee;padding:24px'>"
      "<h2>Chaos Light OTA Update</h2>"
      "<p>Upload LibreTiny <code>.uf2</code> firmware image:</p>"
      "<form method='POST' action='/update' enctype='multipart/form-data'>"
      "<input type='file' name='update' accept='.uf2,.bin,.rbl' required>"
      "<button type='submit'>Upload &amp; Reboot</button></form></body></html>");
  });
  auto handleOtaDone = []() {
    otaActive = false;
    bool ok = !Update.hasError();
    server.send(ok ? 200 : 500, "text/plain", ok ? "Update OK! Rebooting..." : (otaErr.length() ? otaErr : String(Update.errorString())));
    if (ok) {
      flushNvsNow();
      delay(600);
      ESP.restart();
    }
  };
  auto handleOtaUpload = []() {
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      otaActive = true;
      otaErr = "";
      flushNvsNow();
      Serial.printf("[OTA] Start: %s\n", up.filename.c_str());
      if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        otaErr = Update.errorString();
        Serial.printf("[OTA] Begin error: %s\n", otaErr.c_str());
      }
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (up.currentSize > 0 && Update.write(up.buf, up.currentSize) != up.currentSize) {
        otaErr = Update.errorString();
      }
    } else if (up.status == UPLOAD_FILE_END) {
      if (Update.end(true)) Serial.println("[OTA] Success!");
      else { otaErr = Update.errorString(); Serial.printf("[OTA] Error: %s\n", otaErr.c_str()); }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      Update.end();
      otaActive = false;
    }
  };
  server.on("/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  server.on("/api/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  server.on("/api/status", HTTP_GET, []() { server.send(200, "application/json", statusJson()); });
  server.on("/api/set", HTTP_GET, handleSet);
  server.on("/api/notify", HTTP_GET, handleNotify);
  server.on("/api/paint", HTTP_POST, handlePaint);
  server.on("/api/zone", HTTP_GET, handleZone);
  server.on("/api/preset", HTTP_GET, handlePreset);
  server.on("/api/timer", HTTP_GET, handleTimer);
  server.on("/api/pomo", HTTP_GET, handlePomo);
  server.on("/api/auto", HTTP_GET, handleAuto);
  server.on("/api/stream/stop", HTTP_GET, []() { clearStreamForLocalUi(); dirtyRender = true; server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/stream/resume", HTTP_GET, []() { extUdpMute = false; wsStreamMuteUntil = 0; dirtyRender = true; server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/cfg", HTTP_GET, handleCfg);
  server.on("/api/test", HTTP_GET, []() {
    testKind = (server.arg("mode") == "rgb") ? 1 : 0;
    testMode = true; testIdx = 0; lastTestMs = 0;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/reboot", HTTP_GET, []() { server.send(200, "application/json", "{\"ok\":true}"); delay(300); ESP.restart(); });

  server.on("/json/state", HTTP_GET, []() { server.send(200, "application/json", wledStateJson()); });
  server.on("/json/state", HTTP_POST, []() { applyWledJson(server.arg("plain")); server.send(200, "application/json", wledStateJson()); });
  server.on("/json/info", HTTP_GET, []() { server.send(200, "application/json", wledInfoJson()); });
  server.on("/json/eff", HTTP_GET, []() {
    String j = "[";
    for (int i = 0; i < NUM_SCENES; i++) { if (i) j += ","; j += "\"" + String(SCENE_NAMES[i]) + "\""; }
    j += "]";
    server.send(200, "application/json", j);
  });
  server.on("/json/pal", HTTP_GET, []() { server.send(200, "application/json", "[\"Default\"]"); });
  server.on("/json", HTTP_GET, []() { server.send(200, "application/json", "{\"state\":" + wledStateJson() + ",\"info\":" + wledInfoJson() + "}"); });

  server.begin();
  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
  udpWled.begin(UDP_WLED_PORT);
  udpDdp.begin(UDP_DDP_PORT);
}

void loop() {
  server.handleClient();
  if (otaActive) return;
  webSocket.loop();
  handleUdpSync();
  updateEffects();
  flushNvsIfNeeded();
  handleButtons();

  if (pendingWifiAtMs > 0 && (long)(millis() - pendingWifiAtMs) >= 0) {
    pendingWifiAtMs = 0;
    WiFi.begin(customSsid.c_str(), customPass.c_str());
  }
  loopCounter++;
  static unsigned long lastSecTick = 0;
  static uint8_t batTick = 0;
  if (millis() - lastSecTick >= 1000) {
    lastSecTick = millis();
    loopHz = loopCounter;
    loopCounter = 0;
    if (++batTick >= 5) { batTick = 0; updateBattery(); }
    checkClockAutomations();
    bool nowConnected = (WiFi.status() == WL_CONNECTED);
    if (nowConnected && !g_wasWifiConnected) {
      g_wasWifiConnected = true;
      Serial.printf("[WiFi] Connected to %s -> http://%s/\n", WiFi.SSID().c_str(), ipStr(WiFi.localIP()).c_str());
      startMdnsIfReady();
      wb3lConfigTime(tzOffsetSec);
    } else if (!nowConnected) {
      g_wasWifiConnected = false;
      if (millis() - lastWifiProbeMs > 15000) {
        tryNextWifi();
      }
    }
  }
}
