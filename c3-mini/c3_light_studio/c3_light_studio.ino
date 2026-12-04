#include "config.h"
#include "web_ui_gz.h"
#include "driver/gpio.h"

WebServer server(80);
WebSocketsServer webSocket(WS_PORT);
WiFiUDP udpWled;
WiFiUDP udpDdp;
Preferences prefs;
Adafruit_NeoPixel strip(DEFAULT_LED_COUNT, DEFAULT_LED_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool oledReady = false;
bool oledDirty = true;
uint8_t oledPage = 0; // 0=Card, 1=Watchfaces, 2=Faces, 3=Animations, 4=Spectrum, 5=QR
uint8_t oledWatchFace = 0; // 0=Digital, 1=Analog, 2=Flip
uint8_t oledBuddyFace = 0; // 0=Mochi, 1=Cyber, 2=WinkHeart, 3=Hacker, 4=Kitty
uint8_t oledAnimStyle = 0; // 0=Starfield, 1=MatrixRain, 2=OceanWaves, 3=OrbitCube
uint8_t oledMask      = 0x7F; // Bitmask of visible OLED pages (bits 0..6)
uint8_t oledContrast  = 207;  // 10..255 SH1106 contrast
uint8_t oledSetIdx    = 0;    // Cursor index inside on-device Settings App
bool oledFlip         = false;
bool oledInv          = false;
bool oledHdr          = true;
bool oledToasts       = true;
uint8_t oledReact     = 0;    // 0=Normal, 1=OffWithLights, 2=Dim30s, 3=Blank60s
uint8_t oledCycleSec  = 0;    // 0=Off, 10, 20, 60
uint16_t oledSaverSec = 0;    // Inactivity screensaver timeout in sec (0=Off)
uint8_t oledSaverKind = 0;    // 0=Mochi, 1=ActiveFace, 2=ActiveAnim, 3=CycleAnims
unsigned long lastOledMs = 0, oledToastUntil = 0, oledLastActivityMs = 0, lastOledCycleMs = 0;
bool oledSleepOff = false, oledDimmed = false, oledSaverActive = false;
char oledToastTxt[24] = "";
uint8_t prevOledBuf[1024];
bool oledForceFullFlush = true;

uint8_t inputMode     = 0;    // 0=HW-504 Joystick, 1=Single Push Button, 2=Disabled
int8_t inputBtnPin    = JOY_SW_PIN;
bool joyConnected = false;
int joyCenterX = 2048, joyCenterY = 2048;
int8_t joyLookX = 0, joyLookY = 0;
uint8_t joyPresetCursor = 0;

bool batOk         = false;
uint8_t batPct     = 0;
uint16_t batMv     = 0;
float batMvAvg     = 0.0f;

// Top Capacitive Touch Sensor (TTP223 on GPIO 6 -> Pet Mochi + Shortcuts)
bool touchEn         = true;
int8_t touchPin      = DEFAULT_TOUCH_PIN;
uint8_t touchSingle  = 1; // 0=PetOnly, 1=Smart(Pet on Face/Saver, Power else), 2=Power+Pet, 3=Scene+Pet, 4=NextPage
uint8_t touchDouble  = 1; // 0=Off, 1=NextScene, 2=Power, 3=NextPage, 4=NextPreset
uint8_t touchLong    = 0; // 0=Pet&Purr, 1=SmoothDim, 2=Sleep30m, 3=NextPage
bool touchIdleLevel  = false;
unsigned long oledPetUntil = 0;
bool oledPetPopup    = false;

// ====================================================================
// STATE & CONFIGURATION
// ====================================================================
bool powerOn       = true;
uint8_t briPct     = 70;
uint8_t speedPct   = 50;
uint8_t intenPct   = 50;
uint8_t activeFx   = 0;
uint8_t colR       = 255, colG = 180, colB = 84;
uint8_t colR2      = 59,  colG2 = 130, colB2 = 246;
bool reverseDir    = false;
bool mirrorCenter  = false;
bool playlistOn    = false;
unsigned long lastPlaylistMs = 0;
uint8_t playlistIdx = 0;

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
uint16_t ledCount  = DEFAULT_LED_COUNT;
int8_t ledPin      = DEFAULT_LED_PIN;
String colorOrder  = "RGB";
uint16_t maxMa     = DEFAULT_MAX_MA;
bool proxEn           = false;
String proxTarget     = "";
int8_t proxRssi       = -70;
uint8_t proxAway      = 5; // minutes before auto-off when unseen
long tzOffsetSec   = DEFAULT_TZ_OFFSET;
String customSsid  = "";
String customPass  = "";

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

// Streaming & Test
bool streamingActive = false;
bool extSyncBadge = false;
unsigned long lastStreamMs = 0;
bool dirtyStream = false;

bool testMode = false;
int testIdx = 0;
unsigned long lastTestMs = 0;

// Runtime
unsigned long lastFrameMs = 0;
bool dirtyRender = true;
// BLE GATT & Proximity Runtime State
BLECharacteristic* pBleChar = nullptr;
BLEScan* pBleScan           = nullptr;
bool bleClientConnected     = false;
bool bleScanRunning         = false;
unsigned long lastProxScanMs = 0, lastProxSeenMs = 0, lastBleNotifyMs = 0;
bool proxAwayOffSent        = false;

const char* const SCENE_NAMES[NUM_SCENES] = {
  "Solid", "Rainbow", "Aurora", "Meteor", "Breathe", "Fire",
  "Twinkle", "Ocean", "Comet", "Confetti", "Sunset", "Scanner",
  "Candle", "Theater", "Cyber", "Lightning", "Lava", "Matrix"
};
bool nvsDirty = false;
unsigned long lastChangeMs = 0;

// Wi-Fi Multi-AP State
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
  gpio_set_drive_capability((gpio_num_t)ledPin, GPIO_DRIVE_CAP_3);
  stripStarted = true;
  dirtyRender = true;
}

void hsvToRgb(uint16_t h, uint8_t s, uint8_t v, uint8_t& outR, uint8_t& outG, uint8_t& outB) {
  uint32_t packed = Adafruit_NeoPixel::gamma32(Adafruit_NeoPixel::ColorHSV(h, s, v));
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
  if (!powerOn && !testMode && !srActive) {
    lastEstMa = 0;
    strip.clear();
    strip.show();
    return;
  }

  float effectiveBri = briPct;
  if (timerEndMs > 0 && timerTotalMs > 0 && !testMode) {
    long rem = (long)(timerEndMs - millis());
    if (rem <= 0) {
      timerEndMs = 0; timerTotalMs = 0; powerOn = false;
      lastEstMa = 0; strip.clear(); strip.show(); return;
    }
    effectiveBri *= constrain((float)rem / (float)timerTotalMs, 0.05f, 1.0f);
  }

  float fBri = testMode ? 0.65f : (srActive ? 0.85f : (effectiveBri / 100.0f));
  float scale = fBri * fBri * 0.65f + fBri * 0.35f;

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

  for (int i = 0; i < ledCount; i++) {
    int src = i;
    if (!testMode && !streamingActive && !zonesOn && !paintOn && !srActive && pomoMode == 0) {
      if (mirrorCenter) {
        int half = ledCount / 2;
        src = (i <= half) ? i : (ledCount - 1 - i);
        src = constrain(src * 2, 0, ledCount - 1);
      }
      if (reverseDir) src = ledCount - 1 - src;
    }
    uint8_t r = (uint8_t)constrain((int)(bufR[src] * scale), 0, 255);
    uint8_t g = (uint8_t)constrain((int)(bufG[src] * scale), 0, 255);
    uint8_t b = (uint8_t)constrain((int)(bufB[src] * scale), 0, 255);
    strip.setPixelColor(i, r, g, b);
  }
  strip.show();
}

// ====================================================================
// EFFECTS & AUTOMATION RENDERING (18 SCENES)
// ====================================================================
void applyPreset(int id) {
  id = constrain(id, 0, NUM_PRESETS - 1);
  LightPreset& p = presets[id];
  activeFx = p.fx; briPct = p.bri; speedPct = p.spd; intenPct = p.inten;
  colR = p.r; colG = p.g; colB = p.b;
  colR2 = p.r2; colG2 = p.g2; colB2 = p.b2;
  mirrorCenter = p.mir; reverseDir = p.rev;
  zonesOn = false; paintOn = false; powerOn = true; streamingActive = false;
  dirtyRender = true;
}

void updateEffects() {
  unsigned long now = millis();

  if (testMode) {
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

  // Custom Pixel Painter Static Mode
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
        uint16_t h = hueBase + (uint16_t)((i * 65536UL * spread) / max((uint16_t)1, ledCount));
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
      // Ambient dark cloud shimmer
      for (int i = 0; i < ledCount; i++) {
        if (bufR[i] < 10 && bufB[i] < 25) { bufR[i] = 8; bufG[i] = 12; bufB[i] = 28; }
      }
      if (random(100) < map(intenPct, 5, 100, 3, 14)) {
        int start = random(0, max(1, (int)ledCount - 8));
        int len = random(6, min((int)ledCount - start, 28));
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
    case 14: { // Bouncing Physics Balls
      static float bPos[3] = { 0.1f, 0.5f, 0.85f };
      static float bVel[3] = { 0.0f, 0.01f, -0.02f };
      fadeBuffer(60);
      for (int k = 0; k < 3; k++) {
        bVel[k] -= 0.0022f;
        bPos[k] += bVel[k];
        if (bPos[k] <= 0.0f) { bPos[k] = 0.0f; bVel[k] = 0.048f + (k * 0.008f); }
        int px = constrain((int)(bPos[k] * (ledCount - 1)), 0, ledCount - 1);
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
  }
  pushBufferToStrip();
}

// ====================================================================
// REALTIME UDP SYNC (DDP PORT 4048 + WLED UDP PORT 21324)
// ====================================================================
void handleUdpSync() {
  int ddpSize = udpDdp.parsePacket();
  if (ddpSize >= 10) {
    uint8_t pkt[1460];
    int len = udpDdp.read(pkt, min(ddpSize, (int)sizeof(pkt)));
    if (len >= 10 && (pkt[0] & 0xC0) == 0x40) {
      uint32_t offset = ((uint32_t)pkt[4] << 24) | ((uint32_t)pkt[5] << 16) | ((uint32_t)pkt[6] << 8) | pkt[7];
      uint16_t dataLen = ((uint16_t)pkt[8] << 8) | pkt[9];
      int startLed = offset / 3, count = min((int)dataLen, len - 10) / 3;
      for (int i = 0; i < count; i++) {
        int idx = startLed + i;
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[10+i*3]; bufG[idx] = pkt[11+i*3]; bufB[idx] = pkt[12+i*3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = millis(); powerOn = true; dirtyStream = true;
    }
  }

  int wSize = udpWled.parsePacket();
  if (wSize >= 5) {
    uint8_t pkt[1460];
    int len = udpWled.read(pkt, min(wSize, (int)sizeof(pkt)));
    uint8_t proto = pkt[0];
    if (proto == 2 && len >= 5) {
      int count = min((int)ledCount, (len - 2) / 3);
      for (int i = 0; i < count; i++) { bufR[i] = pkt[2+i*3]; bufG[i] = pkt[3+i*3]; bufB[i] = pkt[4+i*3]; }
      streamingActive = true; extSyncBadge = true; lastStreamMs = millis(); powerOn = true; dirtyStream = true;
    } else if (proto == 4 && len >= 7) {
      int startIdx = ((uint16_t)pkt[2] << 8) | pkt[3], count = (len - 4) / 3;
      for (int i = 0; i < count; i++) {
        int idx = startIdx + i;
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[4+i*3]; bufG[idx] = pkt[5+i*3]; bufB[idx] = pkt[6+i*3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = millis(); powerOn = true; dirtyStream = true;
    } else if (proto == 1 && len >= 6) {
      for (int p = 2; p + 3 < len; p += 4) {
        int idx = pkt[p];
        if (idx >= 0 && idx < ledCount) { bufR[idx] = pkt[p+1]; bufG[idx] = pkt[p+2]; bufB[idx] = pkt[p+3]; }
      }
      streamingActive = true; extSyncBadge = true; lastStreamMs = millis(); powerOn = true; dirtyStream = true;
    }
  }
}

// ====================================================================
// NTP CLOCK & DAILY AUTOMATIONS
// ====================================================================
String getClockStr() {
  struct tm t;
  if (!getLocalTime(&t, 0)) return "";
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  return String(buf);
}

void checkClockAutomations() {
  struct tm t;
  if (!getLocalTime(&t, 0)) return;
  int minOfDay = t.tm_hour * 60 + t.tm_min;
  if (minOfDay == lastAutoMinute) return;
  lastAutoMinute = minOfDay;

  if (srEn) {
    int wakeMin = (int)srH * 60 + (int)srM;
    int rampStart = (wakeMin - (int)srDur + 1440) % 1440;
    if (minOfDay == rampStart && !srActive) { srActive = true; srStartMs = millis(); powerOn = true; }
  }
  if (schEn) {
    int onMin = (int)schOnH * 60 + (int)schOnM, offMin = (int)schOffH * 60 + (int)schOffM;
    if (minOfDay == onMin) { powerOn = true; srActive = false; dirtyRender = true; }
    else if (minOfDay == offMin) { powerOn = false; srActive = false; playlistOn = false; dirtyRender = true; }
  }
}

// ====================================================================
// NVS PERSISTENCE
// ====================================================================
bool isTouchPinConflict(int8_t p) {
  if (p < 0 || p > MAX_GPIO_PIN) return true;
  if (p == OLED_SDA_PIN || p == OLED_SCL_PIN || p == BAT_ADC_PIN || p == ledPin || p == inputBtnPin || (BTN2_PIN >= 0 && p == BTN2_PIN)) return true;
#ifdef CONFIG_IDF_TARGET_ESP32C3
  return (p == 8);
#else
  return ((p >= 6 && p <= 11) || p >= 34); // SPI flash & input-only pins without internal pulldown
#endif
}

void loadSettings() {
  if (prefs.begin("c3light", true)) {
    powerOn      = prefs.getBool("on", true);
    briPct       = constrain(prefs.getUChar("bri", 70), 2, 100);
    speedPct     = constrain(prefs.getUChar("spd", 50), 5, 100);
    intenPct     = constrain(prefs.getUChar("int", 50), 5, 100);
    activeFx     = constrain(prefs.getUChar("fx", 0), 0, NUM_SCENES - 1);
    colR         = prefs.getUChar("r", 255); colG = prefs.getUChar("g", 180); colB = prefs.getUChar("b", 84);
    colR2        = prefs.getUChar("r2", 59); colG2 = prefs.getUChar("g2", 130); colB2 = prefs.getUChar("b2", 246);
    reverseDir   = prefs.getBool("rev", false);
    mirrorCenter = prefs.getBool("mir", false);
    zonesOn      = prefs.getBool("zn", false);
    paintOn      = prefs.getBool("pt", false);
    ledCount     = constrain(prefs.getUShort("cnt", DEFAULT_LED_COUNT), 1, MAX_LEDS);
    ledPin       = constrain(prefs.getChar("pin", DEFAULT_LED_PIN), 0, MAX_GPIO_PIN);
    colorOrder   = prefs.getString("ord", "RGB");
    maxMa        = prefs.getUShort("ma", DEFAULT_MAX_MA);
    proxEn         = prefs.getBool("proxEn", false);
    proxTarget     = prefs.getString("proxTgt", "");
    proxRssi       = constrain(prefs.getChar("proxRssi", -70), -95, -40);
    proxAway       = constrain(prefs.getUChar("proxAway", 5), 1, 60);
    oledPage       = constrain(prefs.getUChar("opage", 0), 0, OLED_NUM_PAGES - 1);
    oledWatchFace  = constrain(prefs.getUChar("owf", 0), 0, 6);
    oledBuddyFace  = constrain(prefs.getUChar("obf", 0), 0, 4);
    oledAnimStyle  = constrain(prefs.getUChar("oas", 0), 0, 7);
    oledMask       = prefs.getUChar("omask2", 0x7F) & 0x7F;
    if (oledMask == 0) oledMask = 0x7F;
    oledContrast   = constrain(prefs.getUChar("ocon", 207), 10, 255);
    oledFlip       = prefs.getBool("oflip", false);
    oledInv        = prefs.getBool("oinv", false);
    oledHdr        = prefs.getBool("ohdr", true);
    oledToasts     = prefs.getBool("otoast", true);
    oledReact      = constrain(prefs.getUChar("oreact", 0), 0, 3);
    oledCycleSec   = prefs.getUChar("ocyc", 0);
    oledSaverSec   = constrain(prefs.getUShort("osvr", 0), 0, 3600);
    oledSaverKind  = constrain(prefs.getUChar("osvrk", 0), 0, 3);
    inputMode      = constrain(prefs.getUChar("inmode", 0), 0, 2);
    inputBtnPin    = constrain(prefs.getChar("btnpin", JOY_SW_PIN), 0, MAX_GPIO_PIN);
    touchEn        = prefs.getBool("ten", true);
    touchPin       = constrain(prefs.getChar("tpin", DEFAULT_TOUCH_PIN), 0, MAX_GPIO_PIN);
    if (isTouchPinConflict(touchPin)) {
      touchPin = DEFAULT_TOUCH_PIN;
      nvsDirty = true; lastChangeMs = millis();
    }
    touchSingle    = constrain(prefs.getUChar("ts1", 1), 0, 4);
    touchDouble    = constrain(prefs.getUChar("ts2", 1), 0, 4);
    touchLong      = constrain(prefs.getUChar("tsl", 0), 0, 3);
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

void markDirty() { nvsDirty = true; lastChangeMs = millis(); oledLastActivityMs = lastChangeMs; if (oledSaverActive) { oledSaverActive = false; oledForceFullFlush = true; } oledDirty = true; }

void flushNvsIfNeeded() {
  if (nvsDirty && millis() - lastChangeMs >= 1500) {
    nvsDirty = false;
    if (prefs.begin("c3light", false)) {
      prefs.putBool("on", powerOn); prefs.putUChar("bri", briPct);
      prefs.putUChar("spd", speedPct); prefs.putUChar("int", intenPct); prefs.putUChar("fx", activeFx);
      prefs.putUChar("r", colR); prefs.putUChar("g", colG); prefs.putUChar("b", colB);
      prefs.putUChar("r2", colR2); prefs.putUChar("g2", colG2); prefs.putUChar("b2", colB2);
      prefs.putBool("rev", reverseDir); prefs.putBool("mir", mirrorCenter);
      prefs.putBool("zn", zonesOn); prefs.putBool("pt", paintOn);
      prefs.putUShort("cnt", ledCount); prefs.putChar("pin", ledPin);
      prefs.putString("ord", colorOrder); prefs.putUShort("ma", maxMa);
      prefs.putBool("proxEn", proxEn); prefs.putString("proxTgt", proxTarget);
      prefs.putChar("proxRssi", proxRssi); prefs.putUChar("proxAway", proxAway);
      prefs.putUChar("opage", oledPage); prefs.putUChar("owf", oledWatchFace);
      prefs.putUChar("obf", oledBuddyFace); prefs.putUChar("oas", oledAnimStyle);
      prefs.putUChar("omask2", oledMask); prefs.putUChar("ocon", oledContrast);
      prefs.putBool("oflip", oledFlip); prefs.putBool("oinv", oledInv);
      prefs.putBool("ohdr", oledHdr); prefs.putBool("otoast", oledToasts);
      prefs.putUChar("oreact", oledReact); prefs.putUChar("ocyc", oledCycleSec);
      prefs.putUShort("osvr", oledSaverSec); prefs.putUChar("osvrk", oledSaverKind);
      prefs.putUChar("inmode", inputMode); prefs.putChar("btnpin", inputBtnPin);
      prefs.putBool("ten", touchEn); prefs.putChar("tpin", touchPin);
      prefs.putUChar("ts1", touchSingle); prefs.putUChar("ts2", touchDouble); prefs.putUChar("tsl", touchLong);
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
  int pOn = findJsonValPos(body, "on");
  if (pOn >= 0) {
    if (body.startsWith("true", pOn) || body[pOn] == '1') { powerOn = true; dirtyRender = true; }
    else if (body.startsWith("false", pOn) || body[pOn] == '0') { powerOn = false; dirtyRender = true; }
  }
  int pBri = findJsonValPos(body, "bri");
  if (pBri >= 0) {
    briPct = constrain(map(constrain(body.substring(pBri).toInt(), 0, 255), 0, 255, 2, 100), 2, 100);
    dirtyRender = true;
  }
  int pFx = findJsonValPos(body, "fx");
  if (pFx >= 0) {
    activeFx = constrain(body.substring(pFx).toInt(), 0, NUM_SCENES - 1);
    zonesOn = false; paintOn = false; dirtyRender = true;
  }
  int pPs = findJsonValPos(body, "ps");
  if (pPs >= 0) {
    int pid = body.substring(pPs).toInt();
    if (pid >= 1 && pid <= NUM_PRESETS) applyPreset(pid - 1);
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
        zonesOn = false; paintOn = false; dirtyRender = true;
      }
    }
  }
  markDirty();
}

void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_BIN && length >= 4) {
    if (payload[0] == 0xAA) {
      streamingActive = true; extSyncBadge = false;
      lastStreamMs = millis(); powerOn = true;
      int pxCount = min((int)ledCount, (int)((length - 1) / 3));
      for (int i = 0; i < pxCount; i++) {
        bufR[i] = payload[1+i*3]; bufG[i] = payload[2+i*3]; bufB[i] = payload[3+i*3];
      }
      dirtyStream = true;
    } else if (payload[0] == 0xAB) {
      streamingActive = false; paintOn = true; zonesOn = false; powerOn = true;
      int pxCount = min((int)ledCount, (int)((length - 1) / 3));
      memcpy(paintBuf, payload + 1, pxCount * 3);
      dirtyRender = true; markDirty();
    }
  } else if (type == WStype_TEXT) {
    applyWledJson(String((const char*)payload));
  }
}

// ====================================================================
// JSON STATUS & HTTP HANDLERS
// ====================================================================
String statusJson() {
  String ssidStr = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : String(AP_SSID);
  long remSec = (timerEndMs > millis()) ? (long)((timerEndMs - millis()) / 1000) : 0;
  long pomoRemSec = (pomoMode > 0 && pomoEndMs > millis()) ? (long)((pomoEndMs - millis()) / 1000) : 0;

  String json; json.reserve(1024);
  json = "{";
  json += "\"on\":" + String(powerOn ? "true" : "false") + ",";
  json += "\"bri\":" + String(briPct) + ",\"spd\":" + String(speedPct) + ",\"inten\":" + String(intenPct) + ",\"fx\":" + String(activeFx) + ",";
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
  String pt = proxTarget; pt.replace("\"", "");
  json += "\"maxMa\":" + String(maxMa) + ",\"proxEn\":" + String(proxEn ? "true" : "false") + ",\"proxTarget\":\"" + pt + "\",\"proxRssi\":" + String(proxRssi) + ",\"proxAway\":" + String(proxAway) + ",\"tz\":" + String(tzOffsetSec / 3600.0f, 1) + ",";
  json += "\"timerRem\":" + String(remSec) + ",\"pomoMode\":" + String(pomoMode) + ",\"pomoRem\":" + String(pomoRemSec) + ",";
  json += "\"extSync\":" + String(extSyncBadge ? "true" : "false") + ",\"timeStr\":\"" + getClockStr() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",\"estMa\":" + String(lastEstMa) + ",\"uptime\":" + String(millis() / 1000) + ",\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"srEn\":" + String(srEn ? "true" : "false") + ",\"srH\":" + String(srH) + ",\"srM\":" + String(srM) + ",\"srDur\":" + String(srDur) + ",";
  json += "\"schEn\":" + String(schEn ? "true" : "false") + ",\"schOnH\":" + String(schOnH) + ",\"schOnM\":" + String(schOnM) + ",";
  json += "\"schOffH\":" + String(schOffH) + ",\"schOffM\":" + String(schOffM) + ",";
  json += "\"oPage\":" + String(oledPage) + ",\"oWf\":" + String(oledWatchFace) + ",\"oBf\":" + String(oledBuddyFace) + ",\"oAs\":" + String(oledAnimStyle) + ",";
  json += "\"oMask\":" + String(oledMask) + ",\"oCon\":" + String(oledContrast) + ",\"oFlip\":" + String(oledFlip ? "true" : "false") + ",\"oInv\":" + String(oledInv ? "true" : "false") + ",";
  json += "\"oHdr\":" + String(oledHdr ? "true" : "false") + ",\"oToast\":" + String(oledToasts ? "true" : "false") + ",\"oReact\":" + String(oledReact) + ",\"oCycle\":" + String(oledCycleSec) + ",";
  json += "\"oSaver\":" + String(oledSaverSec) + ",\"oSvrKind\":" + String(oledSaverKind) + ",";
  json += "\"inMode\":" + String(inputMode) + ",\"btnPin\":" + String(inputBtnPin) + ",\"oledOk\":" + String(oledReady ? "true" : "false") + ",\"joyOk\":" + String(joyConnected ? "true" : "false") + ",";
  json += "\"tEn\":" + String(touchEn ? "true" : "false") + ",\"tPin\":" + String(touchPin) + ",\"t1\":" + String(touchSingle) + ",\"t2\":" + String(touchDouble) + ",\"tl\":" + String(touchLong) + ",";
  json += "\"batOk\":" + String(batOk ? "true" : "false") + ",\"batPct\":" + String(batPct) + ",\"batMv\":" + String(batMv) + ",";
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
  return "{\"ver\":\"0.14.0\",\"vid\":2401010,\"name\":\"Chaos Light\",\"arch\":\"esp32c3\",\"udpport\":21324,"
         "\"leds\":{\"count\":" + String(ledCount) + ",\"fps\":50,\"maxpwr\":" + String(maxMa) + ",\"maxseg\":1,\"seglc\":[1]},"
         "\"fxcount\":" + String(NUM_SCENES) + ",\"palcount\":1,\"mac\":\"" + mac + "\",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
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
  streamingActive = false; srActive = false;
  if (server.hasArg("on"))  powerOn      = (server.arg("on").toInt() != 0);
  if (server.hasArg("bri")) briPct       = constrain(server.arg("bri").toInt(), 2, 100);
  if (server.hasArg("spd")) speedPct     = constrain(server.arg("spd").toInt(), 5, 100);
  if (server.hasArg("int")) intenPct     = constrain(server.arg("int").toInt(), 5, 100);
  if (server.hasArg("fx"))  activeFx     = constrain(server.arg("fx").toInt(), 0, NUM_SCENES - 1);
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
  dirtyRender = true; markDirty();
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
  paintOn = true; zonesOn = false; powerOn = true; streamingActive = false;
  dirtyRender = true; markDirty();

  if (doSave && prefs.begin("c3light", false)) {
    prefs.putBytes("paint", paintBuf, ledCount * 3);
    prefs.end();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleZone() {
  int id = constrain(server.arg("id").toInt(), 0, 2);
  zonesOn = true; paintOn = false; powerOn = true; streamingActive = false; playlistOn = false;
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

void handleCfg() {
  bool reinit = false;
  if (server.hasArg("count")) {
    uint16_t nc = constrain(server.arg("count").toInt(), 1, MAX_LEDS);
    if (nc != ledCount) { ledCount = nc; reinit = true; }
  }
  if (server.hasArg("pin")) {
    int8_t np = constrain(server.arg("pin").toInt(), 0, MAX_GPIO_PIN);
    if (np != ledPin) { ledPin = np; reinit = true; }
  }
  if (server.hasArg("order")) {
    String no = server.arg("order"); no.toUpperCase();
    if (no != colorOrder) { colorOrder = no; reinit = true; }
  }
  if (server.hasArg("ma"))   maxMa = constrain(server.arg("ma").toInt(), 0, 5000);
  if (server.hasArg("proxEn"))     proxEn = (server.arg("proxEn") == "1" || server.arg("proxEn") == "true");
  if (server.hasArg("pxEn"))       proxEn = (server.arg("pxEn") == "1" || server.arg("pxEn") == "true");
  if (server.hasArg("proxTarget")) { proxTarget = server.arg("proxTarget"); proxTarget.trim(); proxTarget.toLowerCase(); }
  if (server.hasArg("pxTgt"))      { proxTarget = server.arg("pxTgt"); proxTarget.trim(); proxTarget.toLowerCase(); }
  if (server.hasArg("proxRssi"))   proxRssi = constrain(server.arg("proxRssi").toInt(), -95, -40);
  if (server.hasArg("pxRssi"))     proxRssi = constrain(server.arg("pxRssi").toInt(), -95, -40);
  if (server.hasArg("proxAway"))   proxAway = constrain(server.arg("proxAway").toInt(), 1, 60);
  if (server.hasArg("pxAway"))     proxAway = constrain(server.arg("pxAway").toInt(), 1, 60);
  bool reinitIn = false;
  if (server.hasArg("inMode")) {
    uint8_t nm = constrain(server.arg("inMode").toInt(), 0, 2);
    if (nm != inputMode) { inputMode = nm; reinitIn = true; }
  }
  if (server.hasArg("btnPin")) {
    int8_t np = constrain(server.arg("btnPin").toInt(), 0, MAX_GPIO_PIN);
    if (np != inputBtnPin) { inputBtnPin = np; reinitIn = true; }
  }
  if (reinitIn) setupJoystick();
  bool reinitTouch = false;
  if (server.hasArg("tEn"))  { touchEn = (server.arg("tEn") == "1" || server.arg("tEn") == "true"); reinitTouch = true; }
  if (server.hasArg("tPin")) {
    int8_t nt = constrain(server.arg("tPin").toInt(), 0, MAX_GPIO_PIN);
    if (!isTouchPinConflict(nt) && nt != touchPin) {
      touchPin = nt; reinitTouch = true;
    }
  }
  if (server.hasArg("t1"))   touchSingle = constrain(server.arg("t1").toInt(), 0, 4);
  if (server.hasArg("t2"))   touchDouble = constrain(server.arg("t2").toInt(), 0, 4);
  if (server.hasArg("tl"))   touchLong   = constrain(server.arg("tl").toInt(), 0, 3);
  if (reinitTouch) setupTouch();
  if (server.hasArg("tz")) {
    tzOffsetSec = (long)(server.arg("tz").toFloat() * 3600.0f);
    configTime(tzOffsetSec, 0, "pool.ntp.org", "time.google.com");
  }
  if (server.hasArg("ssid") && server.arg("ssid").length() > 0) {
    customSsid = server.arg("ssid");
    customPass = server.arg("pass");
    WiFi.begin(customSsid.c_str(), customPass.c_str());
  }
  if (reinit) initStrip();
  dirtyRender = true; markDirty();
  server.send(200, "application/json", statusJson());
}

void handleOledApi() {
  bool applyHw = false;
  if (server.hasArg("page")) {
    oledPage = constrain(server.arg("page").toInt(), 0, OLED_NUM_PAGES - 1);
    oledForceFullFlush = true;
  }
  if (server.hasArg("wf"))    oledWatchFace = constrain(server.arg("wf").toInt(), 0, 6);
  if (server.hasArg("bf"))    oledBuddyFace = constrain(server.arg("bf").toInt(), 0, 4);
  if (server.hasArg("as"))    oledAnimStyle = constrain(server.arg("as").toInt(), 0, 7);
  if (server.hasArg("mask")) {
    uint8_t nm = (uint8_t)(server.arg("mask").toInt() & 0x7F);
    oledMask = (nm == 0) ? 0x7F : nm;
    if (!(oledMask & (1 << oledPage))) {
      for (uint8_t i = 0; i < OLED_NUM_PAGES; i++) {
        if (oledMask & (1 << i)) { oledPage = i; break; }
      }
      oledForceFullFlush = true;
    }
  }
  if (server.hasArg("con"))   { oledContrast = constrain(server.arg("con").toInt(), 10, 255); applyHw = true; }
  if (server.hasArg("flip"))  { oledFlip = (server.arg("flip").toInt() != 0); applyHw = true; }
  if (server.hasArg("inv"))   { oledInv  = (server.arg("inv").toInt() != 0); applyHw = true; }
  if (server.hasArg("hdr"))   { oledHdr  = (server.arg("hdr").toInt() != 0); oledForceFullFlush = true; }
  if (server.hasArg("toast")) oledToasts = (server.arg("toast").toInt() != 0);
  if (server.hasArg("react"))   { oledReact = constrain(server.arg("react").toInt(), 0, 3); applyHw = true; }
  if (server.hasArg("cycle"))   oledCycleSec = constrain(server.arg("cycle").toInt(), 0, 240);
  if (server.hasArg("saver"))   oledSaverSec = constrain(server.arg("saver").toInt(), 0, 3600);
  if (server.hasArg("svrKind")) oledSaverKind = constrain(server.arg("svrKind").toInt(), 0, 3);

  if (applyHw && oledReady) sh1106ApplyMode();
  oledLastActivityMs = millis();
  oledSleepOff = false;
  oledDimmed = false;
  oledSaverActive = false;
  oledForceFullFlush = true;
  oledDirty = true;
  markDirty();
  server.send(200, "application/json", "{\"ok\":true}");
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
#ifdef CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  WiFi.begin(targetSsid, targetPass);
  lastWifiProbeMs = millis();
}

void setup() {
  Serial.begin(115200);
  delay(250);
  Serial.println("\n=== Chaos Light ===");

  loadSettings();
  initStrip();
  setupOLED();
  setupJoystick();
  setupBattery();
  setupTouch();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
#ifdef CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  WiFi.setHostname(MDNS_HOST);

  tryNextWifi();
  unsigned long waitStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - waitStart < 10000) {
    delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[WiFi] Connected to %s -> http://%s/\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_AP_STA);
#ifdef CONFIG_IDF_TARGET_ESP32C3
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
    WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 4);
    Serial.printf("[WiFi] Fallback SoftAP ready at http://%s/\n", WiFi.softAPIP().toString().c_str());
  }

  if (MDNS.begin(MDNS_HOST)) {
    MDNS.addService("http", "tcp", 80);
    MDNS.addService("wled", "tcp", 80);
    String mac = WiFi.macAddress(); mac.replace(":", ""); mac.toLowerCase();
    MDNS.addServiceTxt("wled", "tcp", "mac", mac);
  }
  configTime(tzOffsetSec, 0, "pool.ntp.org", "time.google.com");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/manifest.json", HTTP_GET, handleManifest);
  server.on("/api/status", HTTP_GET, []() { server.send(200, "application/json", statusJson()); });
  server.on("/api/set", HTTP_GET, handleSet);
  server.on("/api/paint", HTTP_POST, handlePaint);
  server.on("/api/zone", HTTP_GET, handleZone);
  server.on("/api/preset", HTTP_GET, handlePreset);
  server.on("/api/timer", HTTP_GET, handleTimer);
  server.on("/api/pomo", HTTP_GET, handlePomo);
  server.on("/api/auto", HTTP_GET, handleAuto);
  server.on("/api/oled", HTTP_GET, handleOledApi);
  server.on("/api/stream/stop", HTTP_GET, []() { streamingActive = false; extSyncBadge = false; dirtyRender = true; server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/cfg", HTTP_GET, handleCfg);
  server.on("/api/test", HTTP_GET, []() { testMode = true; testIdx = 0; lastTestMs = 0; server.send(200, "application/json", "{\"ok\":true}"); });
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
  setupBLE();
}

void notifyBleState() {
  if (!pBleChar) return;
  uint8_t pkt[6] = { (uint8_t)(powerOn ? 1 : 0), briPct, activeFx, colR, colG, colB };
  pBleChar->setValue(pkt, 6);
  if (bleClientConnected) pBleChar->notify();
}

class ChaosBleServerCB : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) override {
    bleClientConnected = true;
    notifyBleState();
  }
  void onDisconnect(BLEServer* pServer) override {
    bleClientConnected = false;
    BLEDevice::startAdvertising();
  }
};

class ChaosBleCharCB : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pChar) override {
    String val = pChar->getValue();
    if (val.length() >= 6 && (uint8_t)val[0] <= 1) {
      streamingActive = false; srActive = false;
      powerOn = ((uint8_t)val[0] == 1);
      briPct = constrain((uint8_t)val[1], 2, 100);
      uint8_t fx = (uint8_t)val[2];
      if (fx < NUM_SCENES) { activeFx = fx; zonesOn = false; paintOn = false; playlistOn = false; }
      colR = (uint8_t)val[3]; colG = (uint8_t)val[4]; colB = (uint8_t)val[5];
      dirtyRender = true; markDirty();
      notifyBleState();
    } else if (val.length() > 0 && val[0] == '{') {
      applyWledJson(val);
      notifyBleState();
    }
  }
};

void bleScanCompleteCB(BLEScanResults results) {
  bleScanRunning = false;
  bool seen = false;
  int count = results.getCount();
  for (int i = 0; i < count; i++) {
    BLEAdvertisedDevice dev = results.getDevice(i);
    if (dev.getRSSI() < proxRssi) continue;
    if (proxTarget.length() == 0) { seen = true; break; }
    String addr = String(dev.getAddress().toString().c_str()); addr.toLowerCase();
    String name = dev.haveName() ? String(dev.getName().c_str()) : ""; name.toLowerCase();
    if (addr == proxTarget || name == proxTarget) { seen = true; break; }
  }
  if (seen) {
    lastProxSeenMs = millis();
    if (!powerOn && proxAwayOffSent) {
      powerOn = true; proxAwayOffSent = false;
      dirtyRender = true; markDirty(); notifyBleState();
    }
  }
  if (pBleScan) pBleScan->clearResults();
}

void setupBLE() {
  BLEDevice::init(BLE_DEVICE_NAME);
  BLEServer* pSrv = BLEDevice::createServer();
  pSrv->setCallbacks(new ChaosBleServerCB());
  BLEService* pSvc = pSrv->createService(BLE_SERVICE_UUID);
  pBleChar = pSvc->createCharacteristic(
    BLE_CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE |
    BLECharacteristic::PROPERTY_WRITE_NR | BLECharacteristic::PROPERTY_NOTIFY
  );
  pBleChar->addDescriptor(new BLE2902());
  pBleChar->setCallbacks(new ChaosBleCharCB());
  pSvc->start();
  notifyBleState();

  BLEAdvertising* pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(BLE_SERVICE_UUID);
  pAdv->setScanResponse(true);
  pAdv->setMinPreferred(0x06);
  BLEDevice::startAdvertising();

  pBleScan = BLEDevice::getScan();
  pBleScan->setActiveScan(false);
  pBleScan->setInterval(100);
  pBleScan->setWindow(50);
  lastProxSeenMs = millis();
  Serial.println("[BLE] Advertising " BLE_DEVICE_NAME);
}

void handleBleLoop() {
  unsigned long now = millis();
  if (bleClientConnected && (now - lastBleNotifyMs >= 1000)) {
    lastBleNotifyMs = now;
    uint8_t pkt[6] = { (uint8_t)(powerOn ? 1 : 0), briPct, activeFx, colR, colG, colB };
    if (pBleChar) pBleChar->setValue(pkt, 6);
  }
  if (proxEn && !bleClientConnected && !bleScanRunning) {
    if (now - lastProxScanMs >= 10000) {
      lastProxScanMs = now;
      bleScanRunning = true;
      pBleScan->start(1, bleScanCompleteCB, false);
    }
    if (powerOn && (now - lastProxSeenMs >= (unsigned long)proxAway * 60000UL)) {
      powerOn = false; proxAwayOffSent = true;
      dirtyRender = true; markDirty(); notifyBleState();
    }
  }
}

bool probeJoystickAxis(int pin, int &centerOut) {
  pinMode(pin, INPUT_PULLDOWN);
  delayMicroseconds(300);
  int downVal = analogRead(pin);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(300);
  int upVal = analogRead(pin);
  pinMode(pin, INPUT);
  delayMicroseconds(300);
  if (abs(upVal - downVal) > 2200) return false; // Floating pin guard
  long sum = 0;
  for (int i = 0; i < 6; i++) { sum += analogRead(pin); delayMicroseconds(150); }
  int avg = (int)(sum / 6);
  centerOut = (avg >= 1000 && avg <= 3100) ? avg : 2048;
  return true;
}

void setupJoystick() {
  if (inputMode == 2) {
    joyConnected = false;
    Serial.println("[INPUT] Disabled");
    return;
  }
  if (BTN2_PIN >= 0 && inputBtnPin == BTN2_PIN) inputBtnPin = JOY_SW_PIN;
  pinMode(inputBtnPin, INPUT_PULLUP);
  if (BTN2_PIN >= 0) {
    pinMode(BTN2_PIN, INPUT_PULLUP);
    Serial.printf("[BTN] Dual Push Buttons ready on GPIO %d & GPIO %d\n", inputBtnPin, BTN2_PIN);
  }
  if (inputMode == 0) {
    analogReadResolution(12);
    bool okX = probeJoystickAxis(JOY_X_PIN, joyCenterX);
    bool okY = probeJoystickAxis(JOY_Y_PIN, joyCenterY);
    joyConnected = okX && okY;
    if (joyConnected) {
      Serial.printf("[JOY] HW-504 ready (X=%d Y=%d SW=%d center=%d,%d)\n", JOY_X_PIN, JOY_Y_PIN, inputBtnPin, joyCenterX, joyCenterY);
    } else if (BTN2_PIN < 0) {
      Serial.printf("[JOY] Not detected (SW button still active on GPIO %d)\n", inputBtnPin);
    }
  } else {
    joyConnected = false;
    if (BTN2_PIN < 0) Serial.printf("[BTN] Single Push Button ready on GPIO %d\n", inputBtnPin);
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

void updateBattery() {
  if (!batOk || (inputMode == 0 && joyConnected)) return;
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) { sum += analogReadMilliVolts(BAT_ADC_PIN); delayMicroseconds(120); }
  float mv = (sum / 8.0f) * 2.0f; // 1:1 equal-resistor voltage divider
  if (mv < 2400.0f || mv > 5500.0f) return;
  batMvAvg = (batMvAvg < 100.0f) ? mv : (batMvAvg * 0.8f + mv * 0.2f);
  batMv = (uint16_t)roundf(batMvAvg);
  batPct = batMvToPct(batMv);
}

void setupBattery() {
  if (inputMode == 0 && joyConnected) {
    batOk = false;
    return;
  }
  pinMode(BAT_ADC_PIN, ANALOG);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
  (void)analogReadMilliVolts(BAT_ADC_PIN); // Init ADC1_CH0 once so pull tests stay active
  gpio_pulldown_en((gpio_num_t)BAT_ADC_PIN);
  gpio_pullup_dis((gpio_num_t)BAT_ADC_PIN);
  delayMicroseconds(300);
  int downMv = (int)analogReadMilliVolts(BAT_ADC_PIN);
  gpio_pulldown_dis((gpio_num_t)BAT_ADC_PIN);
  gpio_pullup_en((gpio_num_t)BAT_ADC_PIN);
  delayMicroseconds(300);
  int upMv = (int)analogReadMilliVolts(BAT_ADC_PIN);
  gpio_pullup_dis((gpio_num_t)BAT_ADC_PIN);
  delayMicroseconds(300);

  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) { sum += analogReadMilliVolts(BAT_ADC_PIN); delayMicroseconds(120); }
  float mv = (sum / 8.0f) * 2.0f;
  Serial.printf("[BAT] Probe GPIO%d: down=%dmV up=%dmV est=%.0fmV\n", BAT_ADC_PIN, downMv, upMv, mv);
  // Detect wired divider (10k-100k) while rejecting floating pin (downMv < 200mV & swing > 2650mV)
  if ((upMv - downMv) < 2650 && downMv >= 220 && mv >= 2500.0f && mv <= 5500.0f) {
    batOk = true;
    batMvAvg = mv;
    batMv = (uint16_t)roundf(mv);
    batPct = batMvToPct(batMv);
    Serial.printf("[BAT] Ready on GPIO %d -> %umV (%u%%)\n", BAT_ADC_PIN, batMv, batPct);
  } else {
    batOk = false;
    batPct = 0; batMv = 0; batMvAvg = 0.0f;
    Serial.printf("[BAT] No divider detected on GPIO %d (showing --%%)\n", BAT_ADC_PIN);
  }
}

void setupTouch() {
  if (!touchEn) {
    Serial.println("[TOUCH] Disabled");
    return;
  }
  if (isTouchPinConflict(touchPin)) {
    Serial.printf("[TOUCH] GPIO %d conflicts with reserved pin; resetting to GPIO %d\n", touchPin, DEFAULT_TOUCH_PIN);
    touchPin = DEFAULT_TOUCH_PIN;
    markDirty();
  }
  pinMode(touchPin, INPUT_PULLDOWN);
  delay(25);
  touchIdleLevel = (digitalRead(touchPin) == HIGH);
  Serial.printf("[TOUCH] Top sensor ready on GPIO %d (idle=%s)\n", touchPin, touchIdleLevel ? "HIGH" : "LOW");
}

void triggerMochiPet(unsigned long durMs, bool allowPopup) {
  unsigned long now = millis();
  oledLastActivityMs = now;
  if (oledSaverActive) { oledSaverActive = false; oledForceFullFlush = true; }
  if (allowPopup && oledPage != 2 && !oledSaverActive) {
    if (!oledPetPopup) oledForceFullFlush = true;
    oledPetPopup = true;
  }
  oledPetUntil = now + durMs;
  oledDirty = true;
}

void execTouchAct(uint8_t mode, bool isDouble) {
  if (isDouble) {
    if (mode == 0) return;
    if (mode == 1) {
      streamingActive = false; srActive = false;
      powerOn = true; zonesOn = false; paintOn = false; playlistOn = false;
      activeFx = (activeFx + 1) % NUM_SCENES;
      dirtyRender = true; markDirty(); notifyBleState();
      showOledToast(SCENE_NAMES[activeFx]);
    } else if (mode == 2) {
      streamingActive = false; srActive = false;
      powerOn = !powerOn;
      dirtyRender = true; markDirty(); notifyBleState();
      showOledToast(powerOn ? "Lights ON" : "Lights OFF");
    } else if (mode == 3) {
      stepOledPage(1);
    } else {
      streamingActive = false; srActive = false; playlistOn = false;
      applyPreset(joyPresetCursor);
      char tbuf[20]; snprintf(tbuf, sizeof(tbuf), "Preset #%u", joyPresetCursor + 1);
      joyPresetCursor = (joyPresetCursor + 1) % NUM_PRESETS;
      dirtyRender = true; markDirty(); notifyBleState();
      showOledToast(tbuf);
    }
    return;
  }

  // Single Tap modes: 0=PetOnly, 1=Smart(Pet on Face/Saver, Power else), 2=Power+Pet, 3=Scene+Pet, 4=NextPage
  if (mode == 0 || (mode == 1 && (oledPage == 2 || oledSaverActive))) {
    triggerMochiPet(950, true);
    return;
  }
  if (mode == 1 || mode == 2) {
    streamingActive = false; srActive = false;
    powerOn = !powerOn;
    dirtyRender = true; markDirty(); notifyBleState();
    showOledToast(powerOn ? "Lights ON" : "Lights OFF");
    if (mode == 2) triggerMochiPet(900, false);
  } else if (mode == 3) {
    streamingActive = false; srActive = false;
    powerOn = true; zonesOn = false; paintOn = false; playlistOn = false;
    activeFx = (activeFx + 1) % NUM_SCENES;
    dirtyRender = true; markDirty(); notifyBleState();
    showOledToast(SCENE_NAMES[activeFx]);
    triggerMochiPet(900, false);
  } else if (mode == 4) {
    stepOledPage(1);
  }
}

void handleTouch() {
  if (!touchEn) return;
  unsigned long now = millis();
  static bool lastRaw = false, state = false, longFired = false;
  static unsigned long debMs = 0, pressMs = 0, relMs = 0, dimTickMs = 0;
  static uint8_t taps = 0;
  static int8_t dimDir = 1;

  bool raw = ((digitalRead(touchPin) == HIGH) != touchIdleLevel);
  if (raw != lastRaw) { lastRaw = raw; debMs = now; }
  if ((now - debMs) > 35 && raw != state) {
    state = raw;
    if (state) {
      oledLastActivityMs = now;
      oledDirty = true;
      pressMs = now;
      longFired = false;
      // Instant micro-response when petting while on Mochi/Companion page
      if (oledPage == 2 || oledSaverActive) triggerMochiPet(900, false);
    } else {
      if (longFired) {
        if (touchLong == 0 && oledPetUntil > now + 800UL) oledPetUntil = now + 800UL;
        if (touchLong == 1) dimDir = -dimDir;
        taps = 0;
      } else {
        taps++;
        relMs = now;
        if (taps == 1 && touchDouble == 0) {
          execTouchAct(touchSingle, false);
          taps = 0;
        } else if (taps >= 2) {
          execTouchAct(touchDouble, true);
          taps = 0;
        }
      }
    }
  }

  // Hold / Stroke on top touch sensor
  if (state) {
    if (!longFired && (now - pressMs >= 450)) {
      longFired = true;
      taps = 0;
      if (touchLong == 0) {
        triggerMochiPet(850, true);
      } else if (touchLong == 1) {
        streamingActive = false; srActive = false; powerOn = true;
        dimTickMs = now;
      } else if (touchLong == 2) {
        timerTotalMs = 30UL * 60000UL;
        timerEndMs = now + timerTotalMs;
        powerOn = true; dirtyRender = true;
        showOledToast("Sleep 30m");
      } else if (touchLong == 3) {
        stepOledPage(1);
      }
    } else if (longFired && touchLong == 0) {
      // Continuously keep Mochi purring happily while stroking/holding (ends <=0.8s on release)
      triggerMochiPet(800, true);
    } else if (longFired && touchLong == 1 && (now - pressMs < 4000) && (now - dimTickMs >= 55)) {
      dimTickMs = now;
      int nb = constrain((int)briPct + (dimDir * 3), 2, 100);
      if (nb != briPct) {
        briPct = (uint8_t)nb;
        dirtyRender = true; markDirty(); notifyBleState();
        char bbuf[16]; snprintf(bbuf, sizeof(bbuf), "Bright %u%%", briPct);
        showOledToast(bbuf);
      }
    }
  }

  if (taps == 1 && !state && (now - relMs >= 290)) {
    execTouchAct(touchSingle, false);
    taps = 0;
  }
}

void showOledToast(const char* msg) {
  if (!oledToasts) return;
  snprintf(oledToastTxt, sizeof(oledToastTxt), "%s", msg);
  oledToastUntil = millis() + 1200;
  oledDirty = true;
}

void stepOledPage(int8_t dir) {
  uint8_t m = oledMask ? oledMask : 0x7F;
  for (uint8_t step = 1; step <= OLED_NUM_PAGES; step++) {
    uint8_t np = (uint8_t)((oledPage + OLED_NUM_PAGES + dir * step) % OLED_NUM_PAGES);
    if (m & (1 << np)) {
      oledPage = np;
      oledForceFullFlush = true;
      oledDirty = true;
      markDirty();
      return;
    }
  }
}

void cycleOledSubStyle(int8_t dir) {
  if (oledPage == 1) {
    oledWatchFace = (uint8_t)((oledWatchFace + 7 + dir) % 7);
    static const char* const wfN[7] = { "Digital", "Analog Dial", "Split-Flap", "Minimal", "Classy Dress", "HUD Overload", "Big Stack" };
    showOledToast(wfN[oledWatchFace]);
  } else if (oledPage == 2) {
    oledBuddyFace = (uint8_t)((oledBuddyFace + 5 + dir) % 5);
    static const char* const bfN[5] = { "Mochi", "Cyber Visor", "Wink & Vibes", "Retro Focus", "Cozy Kitty" };
    showOledToast(bfN[oledBuddyFace]);
  } else if (oledPage == 3) {
    oledAnimStyle = (uint8_t)((oledAnimStyle + 8 + dir) % 8);
    static const char* const asN[8] = { "Starfield", "Matrix Rain", "Neon Ocean", "Orbit Cube", "Stickman", "Pong Rally", "Fireworks", "DNA Helix" };
    showOledToast(asN[oledAnimStyle]);
  }
  markDirty();
}

void stepSettingItem(int8_t dir) {
  oledSetIdx = (uint8_t)((oledSetIdx + 13 + dir) % 13);
  oledDirty = true;
}

void applySettingAction() {
  switch (oledSetIdx) {
    case 0: { // OLED Contrast
      static const uint8_t levels[5] = { 40, 95, 150, 207, 255 };
      int next = 0;
      for (int i = 0; i < 5; i++) { if (oledContrast < levels[i]) { next = i; break; } }
      oledContrast = levels[next];
      oledDimmed = false;
      sh1106ApplyMode();
      break;
    }
    case 1: // LED Brightness
      powerOn = true;
      briPct = (briPct < 25) ? 25 : ((briPct < 50) ? 50 : ((briPct < 75) ? 75 : ((briPct < 100) ? 100 : 25)));
      dirtyRender = true; notifyBleState();
      break;
    case 2: // LED Power
      streamingActive = false; srActive = false;
      powerOn = !powerOn;
      dirtyRender = true; notifyBleState();
      break;
    case 3: // Reaction Mode
      oledReact = (oledReact + 1) % 4;
      sh1106ApplyMode();
      break;
    case 4: { // Auto-Cycle
      static const uint8_t cyc[4] = { 0, 10, 20, 60 };
      int next = 0;
      for (int i = 0; i < 4; i++) { if (oledCycleSec < cyc[i]) { next = i; break; } }
      oledCycleSec = cyc[next];
      break;
    }
    case 5: { // Screensaver Timeout
      static const uint16_t svr[6] = { 0, 15, 30, 60, 120, 300 };
      int next = 0;
      for (int i = 0; i < 6; i++) { if (oledSaverSec < svr[i]) { next = i; break; } }
      oledSaverSec = svr[next];
      break;
    }
    case 6: // Screensaver Style
      oledSaverKind = (oledSaverKind + 1) % 4;
      break;
    case 7: // Invert Colors
      oledInv = !oledInv;
      sh1106ApplyMode();
      break;
    case 8: // Flip 180
      oledFlip = !oledFlip;
      sh1106ApplyMode();
      break;
    case 9: // Top Header
      oledHdr = !oledHdr;
      oledForceFullFlush = true;
      break;
    case 10: // HUD Toasts
      oledToasts = !oledToasts;
      break;
    case 11: // Input Device (Joystick / Button)
      inputMode = (inputMode == 0) ? 1 : 0;
      setupJoystick();
      break;
    case 12: // Touch Mode (Off / Pet / Smart / Power / Scene)
      if (!touchEn) { touchEn = true; touchSingle = 0; setupTouch(); }
      else if (touchSingle < 3) touchSingle++;
      else { touchEn = false; setupTouch(); }
      break;
  }
  oledDirty = true;
  markDirty();
}

void handleJoystick() {
  if (inputMode == 2) return;
  unsigned long now = millis();

  // Unified Button Logic (Standalone Push Button or Joystick SW on inputBtnPin, active LOW)
  // Hold = Next OLED Page | 2x = Option / Next Setting | 1x = Action / Edit Setting
  static bool swLastRaw = false, swState = false, swLongFired = false;
  static unsigned long swDebounceMs = 0, swPressMs = 0, swReleaseMs = 0, lastHoldStepMs = 0;
  static uint8_t swTaps = 0;

  bool rawSw = (digitalRead(inputBtnPin) == LOW);
  if (rawSw != swLastRaw) { swLastRaw = rawSw; swDebounceMs = now; }
  if ((now - swDebounceMs) > 35 && rawSw != swState) {
    swState = rawSw;
    if (swState) {
      oledLastActivityMs = now;
      if (oledSaverActive) { oledSaverActive = false; oledForceFullFlush = true; }
      oledDirty = true;
      if (inputMode == 0 && !joyConnected) {
        bool okX = probeJoystickAxis(JOY_X_PIN, joyCenterX);
        bool okY = probeJoystickAxis(JOY_Y_PIN, joyCenterY);
        if (okX && okY) joyConnected = true;
      }
      swPressMs = now;
      swLongFired = false;
    } else if (!swLongFired) {
      swTaps++;
      swReleaseMs = now;
    } else {
      swTaps = 0;
    }
  }

  // Hold (>= 500ms, repeats every 650ms): Change OLED Pages
  static const char* const pgN[OLED_NUM_PAGES] = { "Light Card", "Watchface", "Companion", "Animation", "Spectrum", "QR Connect", "Settings" };
  if (swState) {
    if (!swLongFired && (now - swPressMs >= 500)) {
      swLongFired = true;
      swTaps = 0;
      lastHoldStepMs = now;
      stepOledPage(1);
      showOledToast(pgN[oledPage]);
    } else if (swLongFired && (now - lastHoldStepMs >= 650)) {
      lastHoldStepMs = now;
      stepOledPage(1);
      showOledToast(pgN[oledPage]);
    }
  }

  // Multi-tap commit window (300ms after last release)
  if (swTaps > 0 && !swState && (now - swReleaseMs >= 300)) {
    uint8_t taps = swTaps;
    swTaps = 0;
    if (taps == 1) {
      // Single click: Edit Setting on Settings page, or toggle Power elsewhere
      if (oledPage == 6) {
        applySettingAction();
      } else {
        streamingActive = false; srActive = false;
        powerOn = !powerOn;
        dirtyRender = true; markDirty(); notifyBleState();
        showOledToast(powerOn ? "Lights ON" : "Lights OFF");
      }
    } else if (taps == 2) {
      // Double click: Next item on Settings page, Watchface/Face/Anim on 1-3, Scene on 0/4/5
      if (oledPage == 6) {
        stepSettingItem(1);
      } else if (oledPage >= 1 && oledPage <= 3) {
        cycleOledSubStyle(1);
      } else {
        streamingActive = false; srActive = false;
        powerOn = true; zonesOn = false; paintOn = false; playlistOn = false;
        activeFx = (activeFx + 1) % NUM_SCENES;
        dirtyRender = true; markDirty(); notifyBleState();
        showOledToast(SCENE_NAMES[activeFx]);
      }
    } else if (taps == 3) {
      streamingActive = false; srActive = false;
      powerOn = true;
      briPct = (briPct < 25) ? 25 : ((briPct < 50) ? 50 : ((briPct < 75) ? 75 : ((briPct < 100) ? 100 : 25)));
      dirtyRender = true; markDirty(); notifyBleState();
      char bbuf[16]; snprintf(bbuf, sizeof(bbuf), "Bright %u%%", briPct);
      showOledToast(bbuf);
    } else {
      streamingActive = false; srActive = false; playlistOn = false;
      applyPreset(joyPresetCursor);
      char tbuf[20]; snprintf(tbuf, sizeof(tbuf), "Preset #%u", joyPresetCursor + 1);
      joyPresetCursor = (joyPresetCursor + 1) % NUM_PRESETS;
      dirtyRender = true; markDirty(); notifyBleState();
      showOledToast(tbuf);
    }
  }

  // Secondary Push Button (ESP32-WROOM D5 / BTN2_PIN >= 0, active LOW to GND)
  // 1x = Next OLED Page (or Prev Setting on Page 6) | 2x = Next Sub-Style / Pet | Hold = Pet Mochi
  if (BTN2_PIN >= 0) {
    static bool b2LastRaw = false, b2State = false, b2LongFired = false;
    static unsigned long b2DebMs = 0, b2PressMs = 0, b2RelMs = 0;
    static uint8_t b2Taps = 0;

    bool raw2 = (digitalRead(BTN2_PIN) == LOW);
    if (raw2 != b2LastRaw) { b2LastRaw = raw2; b2DebMs = now; }
    if ((now - b2DebMs) > 35 && raw2 != b2State) {
      b2State = raw2;
      if (b2State) {
        oledLastActivityMs = now;
        if (oledSaverActive) { oledSaverActive = false; oledForceFullFlush = true; }
        oledDirty = true;
        b2PressMs = now;
        b2LongFired = false;
      } else if (b2LongFired) {
        if (oledPetUntil > now + 800UL) oledPetUntil = now + 800UL;
        b2Taps = 0;
      } else {
        b2Taps++;
        b2RelMs = now;
        if (b2Taps >= 2) {
          b2Taps = 0;
          if (oledPage >= 1 && oledPage <= 3) cycleOledSubStyle(1);
          else triggerMochiPet(950, true);
        }
      }
    }
    if (b2State) {
      if (!b2LongFired && (now - b2PressMs >= 450)) {
        b2LongFired = true;
        b2Taps = 0;
        triggerMochiPet(850, true);
      } else if (b2LongFired) {
        triggerMochiPet(800, true);
      }
    }
    if (b2Taps == 1 && !b2State && (now - b2RelMs >= 290)) {
      b2Taps = 0;
      if (oledPage == 6) {
        stepSettingItem(-1);
      } else {
        stepOledPage(1);
        showOledToast(pgN[oledPage]);
      }
    }
  }

  // Dual analog axes (only when HW-504 Joystick mode is active and connected)
  static unsigned long lastAxisMs = 0, lastPageStepMs = 0, lastYStepMs = 0;
  static int8_t xHoldDir = 0, yHoldDir = 0;
  if (inputMode != 0 || !joyConnected || (now - lastAxisMs < 25)) return;
  lastAxisMs = now;

  int dx = analogRead(JOY_X_PIN) - joyCenterX;
  int dy = analogRead(JOY_Y_PIN) - joyCenterY;

  joyLookX = (dx > 500) ? 1 : ((dx < -500) ? -1 : 0);
  joyLookY = (dy > 500) ? 1 : ((dy < -500) ? -1 : 0);

  int8_t dirX = (dx > 950) ? 1 : ((dx < -950) ? -1 : 0);
  if (abs(dx) < 550) xHoldDir = 0;
  if (dirX != 0 && (dirX != xHoldDir || (now - lastPageStepMs >= 420))) {
    xHoldDir = dirX;
    lastPageStepMs = now;
    oledLastActivityMs = now;
    stepOledPage(dirX);
  }

  int8_t dirY = (dy < -950) ? 1 : ((dy > 950) ? -1 : 0);
  if (abs(dy) < 550) yHoldDir = 0;
  if (dirY != 0) {
    oledLastActivityMs = now;
    if (oledPage == 6) {
      if (dirY != yHoldDir || (now - lastYStepMs >= 260)) {
        yHoldDir = dirY;
        lastYStepMs = now;
        stepSettingItem(dirY < 0 ? 1 : -1);
      }
    } else if (oledPage == 1 || oledPage == 2 || oledPage == 3) {
      if (dirY != yHoldDir || (now - lastYStepMs >= 420)) {
        yHoldDir = dirY;
        lastYStepMs = now;
        cycleOledSubStyle(dirY > 0 ? 1 : -1);
      }
    } else if (now - lastYStepMs >= 100) {
      lastYStepMs = now;
      if (!powerOn && dirY > 0) powerOn = true;
      int nb = constrain((int)briPct + (dirY * 4), 2, 100);
      if (nb != briPct || dirY > 0) {
        briPct = (uint8_t)nb;
        dirtyRender = true; markDirty(); notifyBleState();
        char bbuf[16]; snprintf(bbuf, sizeof(bbuf), "Bright %u%%", briPct);
        showOledToast(bbuf);
      }
    }
  }
}

uint8_t oledI2cAddr = 0x3C;

void oledCmd(uint8_t c) {
  Wire.beginTransmission(oledI2cAddr);
  Wire.write(0x00);
  Wire.write(c);
  Wire.endTransmission();
}

void sh1106ClearAll() {
  for (uint8_t page = 0; page < 8; page++) {
    oledCmd(0xB0 | page);
    oledCmd(0x00);
    oledCmd(0x10);
    for (int col = 0; col < 132; col += 32) {
      int n = min(32, 132 - col);
      Wire.beginTransmission(oledI2cAddr);
      Wire.write(0x40);
      for (int i = 0; i < n; i++) Wire.write((uint8_t)0x00);
      Wire.endTransmission();
    }
  }
}

void sh1106Flush() {
  uint8_t* buf = oled.getBuffer();
  if (!buf) return;
  for (uint8_t page = 0; page < 8; page++) {
    uint8_t* row = buf + (page * 128);
    uint8_t* prev = prevOledBuf + (page * 128);
    if (!oledForceFullFlush && memcmp(row, prev, 128) == 0) continue;
    memcpy(prev, row, 128);
    oledCmd(0xB0 | page);
    oledCmd(0x02); // SH1106 visible column starts at 2 (132px GRAM)
    oledCmd(0x10);
    for (int col = 0; col < 128; col += 32) {
      Wire.beginTransmission(oledI2cAddr);
      Wire.write(0x40);
      Wire.write(row + col, 32);
      Wire.endTransmission();
    }
  }
  oledForceFullFlush = false;
}

void sh1106ApplyMode() {
  if (!oledReady) return;
  oledCmd(oledFlip ? 0xA0 : 0xA1);
  oledCmd(oledFlip ? 0xC0 : 0xC8);
  oledCmd(oledInv ? 0xA7 : 0xA6);
  oledCmd(0x81);
  oledCmd(oledDimmed ? 5 : oledContrast);
  oledCmd(oledSleepOff ? 0xAE : 0xAF);
  oledForceFullFlush = true;
}

void setupOLED() {
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  Wire.setClock(400000);
  uint8_t addr = 0;
  for (uint8_t a : { (uint8_t)0x3C, (uint8_t)0x3D }) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { addr = a; break; }
  }
  if (addr && oled.begin(SSD1306_SWITCHCAPVCC, addr, false, false)) {
    oledI2cAddr = addr;
    oledReady = true;

    static const uint8_t initSeq[] = {
      0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
      0xAD, 0x8B, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF,
      0xD9, 0x1F, 0xDB, 0x40, 0x33, 0xA4, 0xA6, 0xAF
    };
    for (uint8_t c : initSeq) oledCmd(c);
    sh1106ClearAll();
    sh1106ApplyMode();
    oledLastActivityMs = millis();

    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setFont(&FreeSansBold9pt7b);
    int16_t x1, y1; uint16_t tw, th;
    oled.getTextBounds("Chaos Light", 0, 32, &x1, &y1, &tw, &th);
    oled.setCursor((128 - (int)tw) / 2 - x1, 32);
    oled.print("Chaos Light");
    oled.setFont(NULL);
    oled.setTextSize(1);
    oled.setCursor(37, 44);
    oled.print("Starting...");
    sh1106Flush();
    Serial.printf("[OLED] SH1106 ready at 0x%02X (SDA=%d SCL=%d)\n", addr, OLED_SDA_PIN, OLED_SCL_PIN);
  } else {
    Serial.println("[OLED] Not detected (skipped)");
  }
}

void drawOledDots(uint8_t page) {
  if (!oledHdr) return;
  int x = 101;
  for (uint8_t i = 0; i < OLED_NUM_PAGES; i++) {
    if (i == page) { oled.fillRoundRect(x, 4, 5, 3, 1, SSD1306_WHITE); x += 7; }
    else           { oled.fillRect(x, 5, 2, 2, SSD1306_WHITE); x += 3; }
  }
}

void drawCompactTimeColon(int x, int y) {
  oled.fillRect(x, y + 1, 1, 2, SSD1306_WHITE);
  oled.fillRect(x, y + 4, 1, 2, SSD1306_WHITE);
}

void drawOledHeader(uint8_t page, bool showDivider) {
  if (!oledHdr) return;
  oled.setFont(NULL);
  oled.setTextSize(1);

  // 5-bar RSSI-reactive tower signal (x = 1..14)
  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI();
    int bars = (rssi >= -55) ? 5 : ((rssi >= -65) ? 4 : ((rssi >= -75) ? 3 : ((rssi >= -85) ? 2 : 1)));
    static const uint8_t bh[5] = { 2, 4, 5, 7, 9 };
    for (int i = 0; i < 5; i++) {
      int bx = 1 + i * 3;
      if (i < bars) oled.fillRect(bx, 10 - bh[i], 2, bh[i], SSD1306_WHITE);
      else          oled.fillRect(bx, 9, 2, 1, SSD1306_WHITE);
    }
  } else {
    oled.drawCircle(7, 6, 3, SSD1306_WHITE);
    oled.drawPixel(7, 6, SSD1306_WHITE);
  }

  // Time with seconds (HH:MM:SS) using compact 1px colons (x = 17..58)
  unsigned long now = millis();
  if (pomoMode > 0 && pomoEndMs > now) {
    unsigned long rem = (pomoEndMs - now) / 1000;
    oled.setCursor(17, 2);
    oled.printf("%s%02lu:%02lu", pomoMode == 1 ? "F" : "B", rem / 60, rem % 60);
  } else if (timerEndMs > now) {
    unsigned long rem = (timerEndMs - now) / 1000;
    oled.setCursor(17, 2);
    oled.printf("S%02lu:%02lu", rem / 60, rem % 60);
  } else {
    struct tm tmNow;
    if (getLocalTime(&tmNow, 0)) {
      oled.setCursor(17, 2);  oled.printf("%02d", tmNow.tm_hour);
      drawCompactTimeColon(30, 2);
      oled.setCursor(32, 2);  oled.printf("%02d", tmNow.tm_min);
      drawCompactTimeColon(45, 2);
      oled.setCursor(47, 2);  oled.printf("%02d", tmNow.tm_sec);
    } else {
      oled.setCursor(17, 2);
      oled.print("--:--:--");
    }
  }

  // Battery icon (x = 63..72) + Battery % (x = 75..98)
  oled.drawRect(63, 2, 9, 7, SSD1306_WHITE);
  oled.fillRect(72, 4, 1, 3, SSD1306_WHITE);
  if (batOk) {
    int fw = (batPct * 5 + 50) / 100;
    if (fw > 0) oled.fillRect(65, 4, constrain(fw, 1, 5), 3, SSD1306_WHITE);
    oled.setCursor(75, 2);
    oled.printf("%u%%", batPct);
  } else {
    oled.setCursor(75, 2);
    oled.print("--%");
  }

  drawOledDots(page);

  if (showDivider) {
    for (int dx = 2; dx < 126; dx += 3) oled.drawPixel(dx, 13, SSD1306_WHITE);
  }
}

static uint8_t qrCacheSize = 0;
static uint8_t qrCacheBits[180];
void cacheOledQrCB(esp_qrcode_handle_t q) {
  int sz = esp_qrcode_get_size(q);
  if (sz > 37) sz = 37;
  qrCacheSize = (uint8_t)sz;
  memset(qrCacheBits, 0, sizeof(qrCacheBits));
  for (int y = 0; y < sz; y++) {
    for (int x = 0; x < sz; x++) {
      if (esp_qrcode_get_module(q, x, y)) {
        int idx = y * sz + x;
        qrCacheBits[idx >> 3] |= (1 << (idx & 7));
      }
    }
  }
}

void drawWatchfacePage(unsigned long now) {
  struct tm tmNow;
  bool hasTime = getLocalTime(&tmNow, 0);
  char dateBuf[20] = "SYNCING TIME";
  if (hasTime) strftime(dateBuf, sizeof(dateBuf), "%a, %d %b", &tmNow);

  if (oledWatchFace == 0) {
    // WATCHFACE 0: DIGITAL BOLD + SECONDS BAR
    drawOledHeader(1, true);
    if (hasTime) {
      char hmBuf[8], secBuf[4];
      strftime(hmBuf, sizeof(hmBuf), "%H:%M", &tmNow);
      strftime(secBuf, sizeof(secBuf), "%S", &tmNow);
      oled.setFont(&FreeSansBold18pt7b);
      int16_t x1, y1; uint16_t tw, th;
      oled.getTextBounds(hmBuf, 0, 42, &x1, &y1, &tw, &th);
      oled.setCursor((104 - (int)tw) / 2 - x1 + 2, 42);
      oled.print(hmBuf);

      oled.setFont(NULL);
      oled.drawRoundRect(106, 28, 19, 14, 3, SSD1306_WHITE);
      oled.setCursor(110, 31);
      oled.print(secBuf);

      int sw = map(tmNow.tm_sec, 0, 59, 4, 122);
      oled.fillRoundRect(3, 48, sw, 2, 1, SSD1306_WHITE);
    } else {
      oled.setFont(&FreeSansBold18pt7b);
      oled.setCursor(22, 42); oled.print("--:--");
      oled.setFont(NULL);
    }
    oled.setCursor(3, 55); oled.print(dateBuf);
    oled.setCursor(98, 55);
    if (powerOn) oled.printf("%3u%%", briPct); else oled.print(" OFF");
  } else if (oledWatchFace == 1) {
    // WATCHFACE 1: CLASSIC ANALOG DIAL
    drawOledHeader(1, false);
    const int cx = 31, cy = 38, r = 23;
    oled.drawCircle(cx, cy, r, SSD1306_WHITE);
    for (int i = 0; i < 12; i++) {
      float a = i * (PI / 6.0f);
      int rIn = (i % 3 == 0) ? (r - 4) : (r - 2);
      oled.drawLine(cx + (int)roundf(sinf(a) * rIn), cy - (int)roundf(cosf(a) * rIn),
                    cx + (int)roundf(sinf(a) * (r - 1)), cy - (int)roundf(cosf(a) * (r - 1)), SSD1306_WHITE);
    }
    if (hasTime) {
      float ah = ((tmNow.tm_hour % 12) + tmNow.tm_min / 60.0f) * (PI / 6.0f);
      float am = (tmNow.tm_min + tmNow.tm_sec / 60.0f) * (PI / 30.0f);
      float as = tmNow.tm_sec * (PI / 30.0f);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(ah) * 12), cy - (int)roundf(cosf(ah) * 12), SSD1306_WHITE);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(am) * 18), cy - (int)roundf(cosf(am) * 18), SSD1306_WHITE);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(as) * 20), cy - (int)roundf(cosf(as) * 20), SSD1306_WHITE);
    }
    oled.fillCircle(cx, cy, 2, SSD1306_WHITE);

    oled.setFont(&FreeSansBold9pt7b);
    oled.setCursor(62, 31);
    if (hasTime) {
      char hmBuf[8]; strftime(hmBuf, sizeof(hmBuf), "%H:%M", &tmNow);
      oled.print(hmBuf);
    } else oled.print("--:--");

    oled.setFont(NULL);
    oled.setCursor(62, 38);
    oled.print(hasTime ? dateBuf : "Waiting NTP");
    for (int dx = 62; dx < 124; dx += 3) oled.drawPixel(dx, 49, SSD1306_WHITE);
    oled.setCursor(62, 54);
    if (powerOn) oled.printf("%s %u%%", SCENE_NAMES[activeFx], briPct);
    else         oled.print("Lights OFF");
  } else if (oledWatchFace == 2) {
    // WATCHFACE 2: SPLIT-FLAP CARDS
    drawOledHeader(1, false);
    oled.drawRoundRect(8, 17, 50, 31, 4, SSD1306_WHITE);
    oled.drawRoundRect(70, 17, 50, 31, 4, SSD1306_WHITE);
    if (hasTime) {
      char hBuf[4], mBuf[4];
      strftime(hBuf, sizeof(hBuf), "%H", &tmNow);
      strftime(mBuf, sizeof(mBuf), "%M", &tmNow);
      oled.setFont(&FreeSansBold12pt7b);
      oled.setCursor(19, 41); oled.print(hBuf);
      oled.setCursor(81, 41); oled.print(mBuf);
    } else {
      oled.setFont(&FreeSansBold12pt7b);
      oled.setCursor(22, 41); oled.print("--");
      oled.setCursor(84, 41); oled.print("--");
    }
    oled.drawFastHLine(9, 32, 48, SSD1306_BLACK);
    oled.drawFastHLine(71, 32, 48, SSD1306_BLACK);
    if ((now / 500) % 2 == 0) {
      oled.fillCircle(64, 28, 2, SSD1306_WHITE);
      oled.fillCircle(64, 37, 2, SSD1306_WHITE);
    }
    oled.setFont(NULL);
    oled.setCursor(8, 54);
    if (hasTime) oled.printf(":%02d", tmNow.tm_sec); else oled.print(":--");
    oled.setCursor(34, 54); oled.print(dateBuf);
    oled.setCursor(100, 54);
    if (powerOn) oled.printf("%3u%%", briPct); else oled.print("OFF");
  } else if (oledWatchFace == 3) {
    // WATCHFACE 3: PURE MINIMAL
    drawOledHeader(1, false);
    oled.setFont(&FreeSansBold18pt7b);
    char hmBuf[8] = "--:--";
    if (hasTime) strftime(hmBuf, sizeof(hmBuf), "%H:%M", &tmNow);
    int16_t x1, y1; uint16_t tw, th;
    oled.getTextBounds(hmBuf, 0, 40, &x1, &y1, &tw, &th);
    oled.setCursor((128 - (int)tw) / 2 - x1, 40);
    oled.print(hmBuf);

    oled.setFont(NULL);
    oled.getTextBounds(dateBuf, 0, 53, &x1, &y1, &tw, &th);
    oled.setCursor((128 - (int)tw) / 2, 52);
    oled.print(dateBuf);
  } else if (oledWatchFace == 4) {
    // WATCHFACE 4: CLASSY DRESS WATCH (Double bezel + Roman markers)
    drawOledHeader(1, false);
    const int cx = 31, cy = 38;
    oled.drawCircle(cx, cy, 24, SSD1306_WHITE);
    oled.drawCircle(cx, cy, 21, SSD1306_WHITE);
    for (int i = 0; i < 12; i++) {
      float a = i * (PI / 6.0f);
      if (i % 3 == 0) {
        oled.drawLine(cx + (int)roundf(sinf(a) * 15), cy - (int)roundf(cosf(a) * 15),
                      cx + (int)roundf(sinf(a) * 19), cy - (int)roundf(cosf(a) * 19), SSD1306_WHITE);
      } else {
        oled.drawPixel(cx + (int)roundf(sinf(a) * 18), cy - (int)roundf(cosf(a) * 18), SSD1306_WHITE);
      }
    }
    if (hasTime) {
      float ah = ((tmNow.tm_hour % 12) + tmNow.tm_min / 60.0f) * (PI / 6.0f);
      float am = (tmNow.tm_min + tmNow.tm_sec / 60.0f) * (PI / 30.0f);
      float as = tmNow.tm_sec * (PI / 30.0f);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(ah) * 10), cy - (int)roundf(cosf(ah) * 10), SSD1306_WHITE);
      oled.drawLine(cx + 1, cy, cx + 1 + (int)roundf(sinf(ah) * 10), cy - (int)roundf(cosf(ah) * 10), SSD1306_WHITE);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(am) * 16), cy - (int)roundf(cosf(am) * 16), SSD1306_WHITE);
      oled.drawLine(cx, cy, cx + (int)roundf(sinf(as) * 18), cy - (int)roundf(cosf(as) * 18), SSD1306_WHITE);
    }
    oled.fillCircle(cx, cy, 2, SSD1306_WHITE);

    oled.setFont(NULL);
    if (hasTime) {
      char dayBuf[8], dmBuf[12], hmBuf[8];
      strftime(dayBuf, sizeof(dayBuf), "%A", &tmNow);
      strftime(dmBuf, sizeof(dmBuf), "%d %b", &tmNow);
      strftime(hmBuf, sizeof(hmBuf), "%H:%M", &tmNow);
      oled.setCursor(64, 17); oled.print(dayBuf);
      oled.drawRect(64, 28, 42, 13, SSD1306_WHITE);
      oled.setCursor(67, 31); oled.print(dmBuf);
      oled.setCursor(64, 46); oled.print(hmBuf);
    } else {
      oled.setCursor(64, 26); oled.print("CHRONO");
      oled.setCursor(64, 38); oled.print("SYNCING");
    }
    oled.drawFastHLine(64, 56, 40, SSD1306_WHITE);
    oled.setCursor(106, 53);
    if (powerOn) oled.printf("%2u%%", briPct); else oled.print("OFF");
  } else if (oledWatchFace == 5) {
    // WATCHFACE 5: OVERWHELMING CYBER TELEMETRY HUD
    drawOledHeader(1, false);
    // Corner HUD brackets
    oled.drawFastHLine(0, 12, 8, SSD1306_WHITE); oled.drawFastVLine(0, 12, 8, SSD1306_WHITE);
    oled.drawFastHLine(120, 12, 8, SSD1306_WHITE); oled.drawFastVLine(127, 12, 8, SSD1306_WHITE);
    oled.drawFastHLine(0, 63, 8, SSD1306_WHITE); oled.drawFastVLine(0, 56, 8, SSD1306_WHITE);
    oled.drawFastHLine(120, 63, 8, SSD1306_WHITE); oled.drawFastVLine(127, 56, 8, SSD1306_WHITE);

    oled.setFont(&FreeSansBold12pt7b);
    oled.setCursor(4, 33);
    if (hasTime) {
      char hmBuf[8]; strftime(hmBuf, sizeof(hmBuf), "%H:%M", &tmNow);
      oled.print(hmBuf);
    } else oled.print("--:--");

    oled.setFont(NULL);
    if (hasTime) {
      oled.setCursor(69, 17); oled.printf(":%02d", tmNow.tm_sec);
      char dmBuf[10]; strftime(dmBuf, sizeof(dmBuf), "%d/%m", &tmNow);
      oled.setCursor(92, 17); oled.print(dmBuf);
    } else {
      oled.setCursor(70, 17); oled.print("NTP..");
    }
    oled.setCursor(69, 27); oled.printf("RSSI:%d", WiFi.RSSI());
    oled.drawFastHLine(4, 37, 120, SSD1306_WHITE);
    oled.setCursor(4, 40);  oled.printf("%s S%u I%u", SCENE_NAMES[activeFx], speedPct, intenPct);
    oled.setCursor(4, 49);  oled.printf("BRI:%u%% MA:%u %s", powerOn ? briPct : 0, lastEstMa, powerOn ? "ON" : "OFF");
    oled.setCursor(4, 57);  oled.printf("UP:%lum MEM:%uK", millis() / 60000UL, (unsigned)(ESP.getFreeHeap() / 1024));
    for (int b = 0; b < 6; b++) {
      int bh = powerOn ? (2 + ((int)(sinf(now * 0.012f + b) * 3 + 3))) : 1;
      oled.fillRect(102 + b * 4, 62 - bh, 2, bh, SSD1306_WHITE);
    }
  } else {
    // WATCHFACE 6: BIG STACK DIGITAL (Apple Numerals Duo vibe)
    drawOledHeader(1, false);
    char hBuf[4] = "--", mBuf[4] = "--", sBuf[4] = "--", dBuf[12] = "SYNCING";
    if (hasTime) {
      strftime(hBuf, sizeof(hBuf), "%H", &tmNow);
      strftime(mBuf, sizeof(mBuf), "%M", &tmNow);
      strftime(sBuf, sizeof(sBuf), ":%S", &tmNow);
      strftime(dBuf, sizeof(dBuf), "%a %d", &tmNow);
    }
    oled.setFont(&FreeSansBold18pt7b);
    oled.setCursor(4, 36);  oled.print(hBuf);
    oled.setCursor(28, 62); oled.print(mBuf);

    oled.setFont(NULL);
    oled.setCursor(82, 18); oled.print(dBuf);
    oled.setFont(&FreeSansBold9pt7b);
    oled.setCursor(82, 37); oled.print(sBuf);
    oled.setFont(NULL);
    oled.setCursor(82, 44); oled.print(SCENE_NAMES[activeFx]);
    oled.drawRoundRect(82, 54, 42, 6, 2, SSD1306_WHITE);
    if (powerOn) oled.fillRoundRect(84, 56, map(briPct, 0, 100, 2, 38), 2, 1, SSD1306_WHITE);
  }
}

void drawOledHeart(int cx, int cy) {
  static const uint8_t rows[6] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
  for (int ry = 0; ry < 6; ry++) {
    for (int rx = 0; rx < 7; rx++) {
      if (rows[ry] & (1 << (6 - rx))) oled.drawPixel(cx - 3 + rx, cy - 3 + ry, SSD1306_WHITE);
    }
  }
}

void drawOledSparkle(int cx, int cy, bool big) {
  oled.drawPixel(cx, cy, SSD1306_WHITE);
  int arm = big ? 2 : 1;
  oled.drawFastHLine(cx - arm, cy, arm * 2 + 1, SSD1306_WHITE);
  oled.drawFastVLine(cx, cy - arm, arm * 2 + 1, SSD1306_WHITE);
}

void drawBuddyFacePage(unsigned long now) {
  if (now < oledPetUntil) {
    // PETTED CUTE-FACE MOCHI (top bar hidden -> full 128x64 canvas, crescent eyes, soft U-smile)
    int bob = (int)roundf(sinf(now * 0.0085f) * 2.0f);

    // Squishy happy crescent eyes (not sharp cat triangles)
    for (int ex : { 40, 88 }) {
      int ey = 27 + bob;
      oled.fillCircle(ex, ey, 11, SSD1306_WHITE);
      oled.fillCircle(ex, ey + 3, 8, SSD1306_BLACK);
      oled.fillRect(ex - 12, ey + 1, 25, 14, SSD1306_BLACK);
    }

    // Soft kawaii cheek blush streaks
    for (int i = 0; i < 3; i++) {
      int bxL = 19 + i * 4, bxR = 99 + i * 4, by = 34 + bob;
      oled.drawLine(bxL, by + 2, bxL + 1, by, SSD1306_WHITE);
      oled.drawLine(bxR, by + 2, bxR + 1, by, SSD1306_WHITE);
    }

    // Sweet rounded U-smile (not 'w' cat snout)
    int sy = 33 + bob;
    oled.fillCircle(64, sy, 6, SSD1306_WHITE);
    oled.fillCircle(64, sy - 2, 5, SSD1306_BLACK);
    oled.fillRect(56, sy - 8, 17, 9, SSD1306_BLACK);

    // Smooth rising pixel hearts & twinkling sparkles across full upper canvas
    int h1y = 28 - (int)fmodf(now * 0.018f, 20.0f);
    int h2y = 32 - (int)fmodf((now + 550) * 0.016f, 22.0f);
    int h1x = 13 + (int)roundf(sinf(now * 0.005f) * 2.0f);
    int h2x = 114 + (int)roundf(cosf(now * 0.005f) * 2.0f);
    drawOledHeart(h1x, h1y);
    drawOledHeart(h2x, h2y);

    bool spPhase = ((now / 220) % 2) == 0;
    drawOledSparkle(22, 10 + bob, spPhase);
    drawOledSparkle(105, 12 + bob, !spPhase);

    // Refined slim 16-pill cozy purr wave ribbon along bottom
    for (int b = 0; b < 16; b++) {
      float env = sinf((b + 0.5f) * PI / 16.0f);
      float wave = 0.5f + 0.5f * sinf(now * 0.011f - b * 0.45f);
      int bh = (int)roundf(2.0f + env * wave * 5.0f);
      oled.fillRoundRect(9 + b * 7, 61 - bh, 4, bh, 1, SSD1306_WHITE);
    }
    return;
  }

  drawOledHeader(2, false);

  unsigned long bMod = now % 4200;
  uint8_t blinkStage = (bMod < 40 || (bMod >= 130 && bMod < 170)) ? 1 : ((bMod >= 40 && bMod < 130) ? 2 : 0);
  float gazeX = (joyLookX != 0) ? (joyLookX * 4.0f) : (sinf(now * 0.0014f) * 4.5f);
  int8_t lookX = (int8_t)roundf(gazeX);
  int8_t lookY = joyLookY;

  if (oledBuddyFace == 0) {
    // FACE 0: KAWAII MOCHI (smooth breathing, 3-stage natural blink, glides gaze; sleeps when OFF)
    int bob = powerOn ? (int)roundf(sinf(now * 0.0028f) * 1.2f) : 0;
    int eyeLx = 28, eyeRx = 76, eyeY = 18 + bob;
    if (!powerOn || blinkStage == 2) {
      oled.fillRoundRect(eyeLx, eyeY + 9, 24, 3, 1, SSD1306_WHITE);
      oled.fillRoundRect(eyeRx, eyeY + 9, 24, 3, 1, SSD1306_WHITE);
      if (!powerOn) {
        oled.setCursor(108, 17);
        oled.print(((now / 600) % 2) ? "zZ" : "Zz");
      }
    } else if (blinkStage == 1) {
      oled.fillRoundRect(eyeLx, eyeY + 6, 24, 10, 4, SSD1306_WHITE);
      oled.fillRoundRect(eyeRx, eyeY + 6, 24, 10, 4, SSD1306_WHITE);
    } else {
      oled.fillRoundRect(eyeLx, eyeY, 24, 22, 8, SSD1306_WHITE);
      oled.fillRoundRect(eyeRx, eyeY, 24, 22, 8, SSD1306_WHITE);
      int px = 12 + lookX, py = 11 + lookY * 3;
      oled.fillCircle(eyeLx + px, eyeY + py, 4, SSD1306_BLACK);
      oled.fillCircle(eyeRx + px, eyeY + py, 4, SSD1306_BLACK);
      oled.drawPixel(eyeLx + px - 1, eyeY + py - 1, SSD1306_WHITE);
      oled.drawPixel(eyeRx + px - 1, eyeY + py - 1, SSD1306_WHITE);
    }
    if (powerOn) {
      oled.drawFastHLine(59, 46 + bob, 10, SSD1306_WHITE);
      oled.drawPixel(58, 45 + bob, SSD1306_WHITE);
      oled.drawPixel(69, 45 + bob, SSD1306_WHITE);
    } else {
      oled.drawCircle(64, 46, 2, SSD1306_WHITE);
    }
    static float smoothLvl[12] = {0};
    for (int b = 0; b < 12; b++) {
      int pxIdx = (b * ledCount) / 12;
      uint32_t c = strip.getPixelColor(pxIdx);
      float target = powerOn ? ((((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF)) / 3.0f) : 0.0f;
      smoothLvl[b] = smoothLvl[b] * 0.65f + target * 0.35f;
      int bh = constrain(map((int)roundf(smoothLvl[b]), 0, 255, 2, 9), 2, 9);
      oled.fillRoundRect(5 + b * 10, 62 - bh, 7, bh, 2, SSD1306_WHITE);
    }
  } else if (oledBuddyFace == 1) {
    // FACE 1: CYBER VISOR SCANNER
    oled.drawRoundRect(10, 17, 108, 26, 6, SSD1306_WHITE);
    oled.fillRoundRect(13, 20, 102, 20, 4, SSD1306_BLACK);
    int scanX = 18 + (int)(46.0f * (1.0f + sinf(now * 0.0045f)));
    oled.fillRoundRect(scanX - 10, 24, 20, 12, 3, SSD1306_WHITE);
    oled.fillRect(scanX - 3, 27, 6, 6, SSD1306_BLACK);
    // Voice equalizer mouth
    for (int m = 0; m < 7; m++) {
      int mh = powerOn ? (2 + ((int)(sinf(now * 0.01f + m) * 4 + 4))) : 2;
      oled.fillRoundRect(41 + m * 7, 56 - mh / 2, 4, mh, 1, SSD1306_WHITE);
    }
  } else if (oledBuddyFace == 2) {
    // FACE 2: WINK & FLOATING HEARTS
    bool wink = ((now % 2600) < 420);
    // Left eye open pill
    oled.fillRoundRect(30, 20, 22, 22, 8, SSD1306_WHITE);
    oled.fillCircle(41 + (lookX / 2), 31 + lookY * 2, 4, SSD1306_BLACK);
    oled.drawPixel(40 + (lookX / 2), 29 + lookY * 2, SSD1306_WHITE);
    // Right eye winks smoothly
    if (wink || blinkStage > 0) {
      oled.drawLine(76, 30, 86, 25, SSD1306_WHITE);
      oled.drawLine(76, 30, 86, 35, SSD1306_WHITE);
      oled.drawLine(76, 31, 86, 26, SSD1306_WHITE);
      oled.drawLine(76, 31, 86, 36, SSD1306_WHITE);
    } else {
      oled.fillRoundRect(74, 20, 22, 22, 8, SSD1306_WHITE);
      oled.fillCircle(85 + (lookX / 2), 31 + lookY * 2, 4, SSD1306_BLACK);
      oled.drawPixel(84 + (lookX / 2), 29 + lookY * 2, SSD1306_WHITE);
    }
    // Wide cheerful grin
    oled.fillRoundRect(54, 48, 20, 7, 3, SSD1306_WHITE);
    oled.fillRect(54, 46, 20, 4, SSD1306_BLACK);
    // Floating heart when winking/happy
    int hy = 38 - (int)fmodf(now * 0.015f, 24.0f);
    int hx = 108 + (int)roundf(sinf(now * 0.006f) * 3.0f);
    drawOledHeart(hx, hy);
  } else if (oledBuddyFace == 3) {
    // FACE 3: RETRO FOCUS BOT
    int sx = (int)roundf(sinf(now * 0.002f) * 6.0f) + lookX;
    if (blinkStage == 2) {
      oled.fillRect(26, 28, 28, 3, SSD1306_WHITE);
      oled.fillRect(74, 28, 28, 3, SSD1306_WHITE);
    } else {
      oled.fillRoundRect(26, 18, 28, 20, 3, SSD1306_WHITE);
      oled.fillRoundRect(74, 18, 28, 20, 3, SSD1306_WHITE);
      oled.fillRect(36 + sx, 24 + lookY * 3, 8, 8, SSD1306_BLACK);
      oled.fillRect(84 + sx, 24 + lookY * 3, 8, 8, SSD1306_BLACK);
    }
    oled.drawFastHLine(52, 47, 24, SSD1306_WHITE);
    oled.drawFastHLine(72, 46, 5, SSD1306_WHITE);
    for (int i = 0; i < 16; i++) {
      if (((now / 120 + i * 3) % 5) == 0) oled.fillRect(16 + i * 6, 56, 4, 4, SSD1306_WHITE);
      else                                oled.drawPixel(17 + i * 6, 58, SSD1306_WHITE);
    }
  } else {
    // FACE 4: COZY KITTY
    int earWiggle = ((now / 900) % 4 == 0) ? 1 : 0;
    oled.fillTriangle(22, 24, 28, 13 + earWiggle, 40, 22, SSD1306_WHITE);
    oled.fillTriangle(106, 24, 100, 13, 88, 22, SSD1306_WHITE);
    oled.fillTriangle(26, 22, 29, 16 + earWiggle, 36, 21, SSD1306_BLACK);
    oled.fillTriangle(102, 22, 99, 16, 92, 21, SSD1306_BLACK);
    // Happy ^ ^ eyes or round blinking eyes
    bool happy = ((now / 2500) % 2 == 0) || blinkStage == 2 || !powerOn;
    if (happy) {
      oled.drawLine(34, 36, 42, 29, SSD1306_WHITE); oled.drawLine(42, 29, 50, 36, SSD1306_WHITE);
      oled.drawLine(34, 37, 42, 30, SSD1306_WHITE); oled.drawLine(42, 30, 50, 37, SSD1306_WHITE);
      oled.drawLine(78, 36, 86, 29, SSD1306_WHITE); oled.drawLine(86, 29, 94, 36, SSD1306_WHITE);
      oled.drawLine(78, 37, 86, 30, SSD1306_WHITE); oled.drawLine(86, 30, 94, 37, SSD1306_WHITE);
    } else {
      oled.fillCircle(42, 34, 7, SSD1306_WHITE);
      oled.fillCircle(86, 34, 7, SSD1306_WHITE);
      oled.fillCircle(42 + (lookX / 2), 34 + lookY * 2, 3, SSD1306_BLACK);
      oled.fillCircle(86 + (lookX / 2), 34 + lookY * 2, 3, SSD1306_BLACK);
    }
    // Kitty whiskers + 'w' mouth
    oled.drawLine(14, 34, 26, 36, SSD1306_WHITE); oled.drawLine(14, 41, 26, 41, SSD1306_WHITE);
    oled.drawLine(114, 34, 102, 36, SSD1306_WHITE); oled.drawLine(114, 41, 102, 41, SSD1306_WHITE);
    oled.drawCircle(61, 47, 3, SSD1306_WHITE);
    oled.drawCircle(67, 47, 3, SSD1306_WHITE);
    oled.fillRect(57, 43, 14, 4, SSD1306_BLACK);
  }
}

void drawAmbientAnimPage(unsigned long now) {
  drawOledHeader(3, false);
  static unsigned long lastAnimMs = 0;
  float dt = (lastAnimMs == 0) ? 0.036f : constrain((now - lastAnimMs) * 0.001f, 0.005f, 0.08f);
  lastAnimMs = now;

  if (oledAnimStyle == 0) {
    // ANIM 0: 3D STARFIELD WARP (dt-normalized smooth 28fps)
    struct Star3D { float x, y, z; };
    static Star3D stars[28];
    static bool starsInit = false;
    if (!starsInit) {
      starsInit = true;
      for (int i = 0; i < 28; i++) {
        stars[i].x = random(-60, 61); stars[i].y = random(-25, 26); stars[i].z = random(10, 100);
      }
    }
    for (int i = 0; i < 28; i++) {
      float pz = stars[i].z;
      stars[i].z -= dt * 42.0f;
      if (stars[i].z <= 2.0f) {
        stars[i].x = random(-60, 61); stars[i].y = random(-25, 26); stars[i].z = 98.0f;
        pz = 98.0f;
      }
      int sx = 64 + (int)(stars[i].x * 42.0f / stars[i].z);
      int sy = 39 + (int)(stars[i].y * 36.0f / stars[i].z);
      int px = 64 + (int)(stars[i].x * 42.0f / min(99.0f, pz + 4.0f));
      int py = 39 + (int)(stars[i].y * 36.0f / min(99.0f, pz + 4.0f));
      if (sx >= 0 && sx < 128 && sy >= 14 && sy < 64) {
        oled.drawLine(px, py, sx, sy, SSD1306_WHITE);
        if (stars[i].z < 35.0f) oled.fillCircle(sx, sy, 1, SSD1306_WHITE);
      }
    }
  } else if (oledAnimStyle == 1) {
    // ANIM 1: MATRIX RAIN (dt-normalized)
    static float dropY[16], dropSpd[16];
    static bool rainInit = false;
    if (!rainInit) {
      rainInit = true;
      for (int i = 0; i < 16; i++) { dropY[i] = random(-30, 48); dropSpd[i] = random(24, 56); }
    }
    for (int c = 0; c < 16; c++) {
      dropY[c] += dropSpd[c] * dt;
      if (dropY[c] > 80.0f) { dropY[c] = random(-20, 0); dropSpd[c] = random(24, 56); }
      int x = 3 + c * 8;
      for (int t = 0; t < 5; t++) {
        int y = 14 + (int)dropY[c] - t * 6;
        if (y >= 15 && y < 62) {
          if (t == 0) oled.fillRect(x, y, 3, 4, SSD1306_WHITE);
          else if (t < 3) oled.fillRect(x + 1, y, 2, 3, SSD1306_WHITE);
          else oled.drawPixel(x + 1, y + 1, SSD1306_WHITE);
        }
      }
    }
  } else if (oledAnimStyle == 2) {
    // ANIM 2: DUAL SINE OCEAN + FIREFLIES
    float t = now * 0.004f;
    for (int x = 0; x < 128; x += 2) {
      int y1 = 42 + (int)(9.0f * sinf(x * 0.065f + t));
      int y2 = 48 + (int)(6.0f * sinf(x * 0.09f - t * 1.3f));
      oled.fillCircle(x, y1, 1, SSD1306_WHITE);
      oled.drawPixel(x, y2, SSD1306_WHITE);
    }
    for (int f = 0; f < 6; f++) {
      int fx = (int)(64 + 54.0f * sinf(t * 0.4f + f * 1.1f));
      int fy = 22 + (int)(7.0f * cosf(t * 0.7f + f * 1.7f));
      oled.fillCircle(fx, fy, ((now / 250 + f) % 3 == 0) ? 1 : 0, SSD1306_WHITE);
      oled.drawPixel(fx, fy, SSD1306_WHITE);
    }
  } else if (oledAnimStyle == 3) {
    // ANIM 3: 3D ROTATING WIREFRAME CUBE + ORBITING DOT
    float a = now * 0.0022f, b = now * 0.0014f;
    float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    static const int8_t v[8][3] = {
      {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
      {-1,-1, 1},{1,-1, 1},{1,1, 1},{-1,1, 1}
    };
    static const uint8_t e[12][2] = {
      {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
    };
    int px[8], py[8];
    for (int i = 0; i < 8; i++) {
      float x1 = v[i][0] * ca - v[i][2] * sa;
      float z1 = v[i][0] * sa + v[i][2] * ca;
      float y2 = v[i][1] * cb - z1 * sb;
      float z2 = v[i][1] * sb + z1 * cb + 3.4f;
      px[i] = 64 + (int)(x1 * 48.0f / z2);
      py[i] = 39 + (int)(y2 * 48.0f / z2);
    }
    for (int i = 0; i < 12; i++) {
      oled.drawLine(px[e[i][0]], py[e[i][0]], px[e[i][1]], py[e[i][1]], SSD1306_WHITE);
    }
    int ox = 64 + (int)(46.0f * cosf(a * 1.4f)), oy = 39 + (int)(16.0f * sinf(a * 1.4f));
    oled.fillCircle(ox, oy, 2, SSD1306_WHITE);
  } else if (oledAnimStyle == 4) {
    // ANIM 4: STICKMAN RUN & JUMP OVER HURDLES (dt-normalized)
    static float obsX = 132.0f;
    obsX -= dt * 44.0f;
    if (obsX < -10.0f) obsX = 136.0f;

    const int sx = 34;
    int jump = 0;
    float dObs = obsX - sx;
    if (dObs > -16.0f && dObs < 24.0f) {
      float u = (dObs + 16.0f) / 40.0f;
      jump = (int)(17.0f * sinf(u * PI));
    }

    int groundY = 58;
    int hipY = groundY - 12 - jump;
    int shY = hipY - 12;
    int headY = shY - 6;

    oled.drawFastHLine(0, groundY, 128, SSD1306_WHITE);
    int scroll = (int)((now / 28) % 16);
    for (int gx = -scroll; gx < 128; gx += 16) oled.drawFastHLine(gx, 61, 6, SSD1306_WHITE);
    if (obsX >= 0 && obsX < 124) oled.fillRoundRect((int)obsX, groundY - 9, 6, 9, 1, SSD1306_WHITE);

    oled.drawCircle(sx + 1, headY, 4, SSD1306_WHITE);
    oled.drawLine(sx, shY, sx - 1, hipY, SSD1306_WHITE);

    float ph = now * 0.015f;
    int armA = (int)(sinf(ph) * 7.0f), armB = -armA;
    oled.drawLine(sx, shY + 2, sx + armA, shY + 8 - abs(armA) / 3, SSD1306_WHITE);
    oled.drawLine(sx, shY + 2, sx + armB, shY + 8 - abs(armB) / 3, SSD1306_WHITE);

    if (jump > 3) {
      oled.drawLine(sx - 1, hipY, sx + 5, hipY + 4, SSD1306_WHITE);
      oled.drawLine(sx + 5, hipY + 4, sx + 4, hipY + 9, SSD1306_WHITE);
      oled.drawLine(sx - 1, hipY, sx - 6, hipY + 5, SSD1306_WHITE);
      oled.drawLine(sx - 6, hipY + 5, sx - 9, hipY + 9, SSD1306_WHITE);
    } else {
      int legA = (int)(sinf(ph) * 8.0f), legB = -legA;
      oled.drawLine(sx - 1, hipY, sx + legA / 2, hipY + 6, SSD1306_WHITE);
      oled.drawLine(sx + legA / 2, hipY + 6, sx + legA, groundY - 1, SSD1306_WHITE);
      oled.drawLine(sx - 1, hipY, sx + legB / 2, hipY + 6, SSD1306_WHITE);
      oled.drawLine(sx + legB / 2, hipY + 6, sx + legB, groundY - 1, SSD1306_WHITE);
    }
  } else if (oledAnimStyle == 5) {
    // ANIM 5: RETRO PONG RALLY (dt-normalized)
    static float bx = 64, by = 38, vx = 42.0f, vy = 26.0f;
    bx += vx * dt; by += vy * dt;
    if (by < 16 || by > 60) { vy = -vy; by = constrain(by, 16.0f, 60.0f); }
    if (bx <= 9) { vx = fabsf(vx); bx = 9; }
    if (bx >= 118) { vx = -fabsf(vx); bx = 118; }
    int pL = constrain((int)by - 7 + (int)(sinf(now * 0.003f) * 3), 15, 49);
    int pR = constrain((int)by - 7 - (int)(cosf(now * 0.003f) * 3), 15, 49);
    for (int y = 15; y < 63; y += 4) oled.drawFastVLine(64, y, 2, SSD1306_WHITE);
    oled.fillRoundRect(4, pL, 3, 14, 1, SSD1306_WHITE);
    oled.fillRoundRect(121, pR, 3, 14, 1, SSD1306_WHITE);
    oled.drawLine((int)(bx - vx * 0.08f), (int)(by - vy * 0.08f), (int)bx, (int)by, SSD1306_WHITE);
    oled.fillCircle((int)bx, (int)by, 2, SSD1306_WHITE);
  } else if (oledAnimStyle == 6) {
    // ANIM 6: FIREWORKS BURST (dt-normalized dual-ring)
    static float rx = 64, ry = 60, rad = 0;
    static bool burst = false;
    if (!burst) {
      ry -= dt * 46.0f;
      oled.drawLine((int)rx, (int)ry, (int)rx, (int)ry + 6, SSD1306_WHITE);
      if (ry <= 29.0f) { burst = true; rad = 2.0f; }
    } else {
      rad += dt * 30.0f;
      for (int i = 0; i < 12; i++) {
        float a = i * (PI / 6.0f);
        int sx = (int)rx + (int)(cosf(a) * rad);
        int sy = (int)ry + (int)(sinf(a) * rad) + (int)(rad * rad * 0.015f);
        int tx = (int)rx + (int)(cosf(a) * max(0.0f, rad - 4.0f));
        int ty = (int)ry + (int)(sinf(a) * max(0.0f, rad - 4.0f)) + (int)(rad * rad * 0.01f);
        if (sx >= 2 && sx < 126 && sy >= 14 && sy < 62) {
          oled.drawLine(tx, ty, sx, sy, SSD1306_WHITE);
          oled.fillCircle(sx, sy, 1, SSD1306_WHITE);
        }
        if (rad > 8.0f) {
          int ix = (int)rx + (int)(cosf(a + 0.26f) * (rad * 0.55f));
          int iy = (int)ry + (int)(sinf(a + 0.26f) * (rad * 0.55f)) + (int)(rad * rad * 0.008f);
          if (ix >= 2 && ix < 126 && iy >= 14 && iy < 62) oled.drawPixel(ix, iy, SSD1306_WHITE);
        }
      }
      if (rad > 26.0f) { burst = false; rx = random(24, 104); ry = 61; }
    }
  } else {
    // ANIM 7: 3D DNA DOUBLE HELIX
    float t = now * 0.005f;
    for (int x = 6; x < 122; x += 6) {
      float ph = x * 0.075f + t;
      int y1 = 38 + (int)(16.0f * sinf(ph));
      int y2 = 38 - (int)(16.0f * sinf(ph));
      if ((x / 6) % 2 == 0) oled.drawLine(x, y1, x, y2, SSD1306_WHITE);
      oled.fillCircle(x, y1, (cosf(ph) > 0) ? 2 : 1, SSD1306_WHITE);
      oled.fillCircle(x, y2, (cosf(ph) < 0) ? 2 : 1, SSD1306_WHITE);
    }
  }
}

void drawSpectrumPage() {
  drawOledHeader(4, true);
  // 24-bar live pixel visualizer mirrored symmetrically from GPIO 2
  for (int b = 0; b < 24; b++) {
    int pxIdx = (b * ledCount) / 24;
    uint32_t c = strip.getPixelColor(pxIdx);
    int lvl = powerOn ? ((((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF)) / 3) : 0;
    int bh = constrain(map(lvl, 0, 255, 2, 32), 2, 32);
    oled.fillRoundRect(4 + b * 5, 48 - bh, 3, bh, 1, SSD1306_WHITE);
  }
  oled.setFont(NULL);
  oled.setCursor(4, 54);
  oled.printf("#%02X%02X%02X", colR, colG, colB);
  oled.setCursor(62, 54);
  oled.printf("S%u I%u", speedPct, intenPct);
  oled.setCursor(102, 54);
  if (powerOn) oled.printf("%3u%%", briPct); else oled.print("OFF");
}

void updateOLED() {
  if (!oledReady) return;
  unsigned long now = millis();

  // Auto-cycle enabled pages when configured
  if (oledCycleSec > 0 && (now - lastOledCycleMs >= (unsigned long)oledCycleSec * 1000UL)) {
    lastOledCycleMs = now;
    stepOledPage(1);
  }

  // Reactivity: sleep or auto-dim OLED based on oledReact
  bool wantSleep = (oledReact == 1 && !powerOn) || (oledReact == 3 && (now - oledLastActivityMs >= 60000UL));
  if (wantSleep != oledSleepOff) {
    oledSleepOff = wantSleep;
    oledCmd(oledSleepOff ? 0xAE : 0xAF);
    if (!oledSleepOff) oledForceFullFlush = true;
  }
  if (oledSleepOff) return;

  bool wantDim = (oledReact == 2 && (now - oledLastActivityMs >= 30000UL));
  if (wantDim != oledDimmed) {
    oledDimmed = wantDim;
    oledCmd(0x81);
    oledCmd(oledDimmed ? 5 : oledContrast);
  }

  bool wantSaver = (oledSaverSec > 0) && (now - oledLastActivityMs >= (unsigned long)oledSaverSec * 1000UL);
  if (wantSaver != oledSaverActive) {
    oledSaverActive = wantSaver;
    oledForceFullFlush = true;
  }

  if (oledPetPopup && now >= oledPetUntil) {
    oledPetPopup = false;
    oledForceFullFlush = true;
  }

  unsigned long minInterval = oledDirty ? 36 : ((oledSaverActive || (now < oledPetUntil) || (oledPage >= 2 && oledPage <= 4)) ? 36 : 220);
  if (now - lastOledMs < minInterval) return;
  lastOledMs = now;
  oledDirty = false;

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);

  if (oledPetPopup && now < oledPetUntil) {
    uint8_t sb = oledBuddyFace; oledBuddyFace = 0; drawBuddyFacePage(now); oledBuddyFace = sb;
    sh1106Flush();
    return;
  }

  if (oledSaverActive) {
    if (oledSaverKind == 0) {
      uint8_t sb = oledBuddyFace; oledBuddyFace = 0; drawBuddyFacePage(now); oledBuddyFace = sb;
    } else if (oledSaverKind == 1) {
      drawBuddyFacePage(now);
    } else if (oledSaverKind == 2) {
      drawAmbientAnimPage(now);
    } else {
      uint8_t sa = oledAnimStyle; oledAnimStyle = (uint8_t)((now / 15000UL) % 8);
      drawAmbientAnimPage(now); oledAnimStyle = sa;
    }
    sh1106Flush();
    return;
  }

  if (oledPage == 0) {
    drawOledHeader(0, true);
    const char* mode = streamingActive ? "Stream" : (paintOn ? "Paint" : (zonesOn ? "Zones" : SCENE_NAMES[activeFx]));
    oled.setFont(&FreeSansBold9pt7b);
    oled.setCursor(3, 32);
    oled.print(mode);

    oled.fillRect(92, 16, 36, 20, SSD1306_BLACK);
    if (powerOn) {
      oled.fillRoundRect(95, 18, 30, 16, 4, SSD1306_WHITE);
      oled.setFont(NULL);
      oled.setTextColor(SSD1306_BLACK);
      oled.setCursor(104, 22);
      oled.print("ON");
      oled.setTextColor(SSD1306_WHITE);
    } else {
      oled.drawRoundRect(95, 18, 30, 16, 4, SSD1306_WHITE);
      oled.setFont(NULL);
      oled.setCursor(101, 22);
      oled.print("OFF");
    }

    oled.setFont(NULL);
    oled.drawRoundRect(3, 41, 88, 7, 3, SSD1306_WHITE);
    if (powerOn) {
      int fillW = map(briPct, 0, 100, 4, 84);
      oled.fillRoundRect(5, 43, fillW, 3, 1, SSD1306_WHITE);
    }
    oled.setCursor(96, 41);
    oled.printf("%3u%%", powerOn ? briPct : 0);

    oled.fillCircle(5, 58, 2, SSD1306_WHITE);
    oled.setCursor(11, 55);
    if (pomoMode > 0 && pomoEndMs > now) {
      unsigned long rem = (pomoEndMs - now) / 1000;
      oled.printf("%s %02lu:%02lu", pomoMode == 1 ? "Focus" : "Break", rem / 60, rem % 60);
    } else if (timerEndMs > now) {
      unsigned long rem = (timerEndMs - now) / 1000;
      oled.printf("Sleep %02lu:%02lu", rem / 60, rem % 60);
    } else if (WiFi.status() == WL_CONNECTED) {
      oled.print(WiFi.localIP());
    } else {
      oled.print(WiFi.softAPIP());
    }
  } else if (oledPage == 1) {
    drawWatchfacePage(now);
  } else if (oledPage == 2) {
    drawBuddyFacePage(now);
  } else if (oledPage == 3) {
    drawAmbientAnimPage(now);
  } else if (oledPage == 4) {
    drawSpectrumPage();
  } else if (oledPage == 5) {
    // PAGE 5: QUICK-CONNECT QR CARD
    static String lastQrText = "";
    String qrText;
    if (WiFi.status() == WL_CONNECTED) {
      qrText = "http://" + WiFi.localIP().toString() + "/";
    } else {
      qrText = String("WIFI:T:WPA;S:") + AP_SSID + ";P:" + AP_PASS + ";;";
    }
    if (qrText != lastQrText) {
      lastQrText = qrText;
      esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
      cfg.display_func = cacheOledQrCB;
      cfg.max_qrcode_version = 4;
      cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
      esp_qrcode_generate(&cfg, qrText.c_str());
    }

    oled.fillRoundRect(2, 2, 60, 60, 4, SSD1306_WHITE);
    if (qrCacheSize > 0) {
      int scale = (qrCacheSize <= 29) ? 2 : 1;
      int box = qrCacheSize * scale;
      int off = 2 + (60 - box) / 2;
      for (int y = 0; y < qrCacheSize; y++) {
        for (int x = 0; x < qrCacheSize; x++) {
          int idx = y * qrCacheSize + x;
          if (qrCacheBits[idx >> 3] & (1 << (idx & 7))) {
            oled.fillRect(off + x * scale, off + y * scale, scale, scale, SSD1306_BLACK);
          }
        }
      }
    }

    drawOledDots(5);

    oled.setFont(&FreeSansBold9pt7b);
    oled.setCursor(67, 26);
    oled.print(WiFi.status() == WL_CONNECTED ? "Scan" : "Join");

    oled.setFont(NULL);
    oled.setTextSize(1);
    if (WiFi.status() == WL_CONNECTED) {
      String ip = WiFi.localIP().toString();
      int d2 = ip.indexOf('.', ip.indexOf('.') + 1);
      oled.setCursor(67, 34);
      oled.print(d2 > 0 ? ip.substring(0, d2 + 1) : ip);
      if (d2 > 0) {
        oled.setCursor(67, 43);
        oled.print(ip.substring(d2 + 1));
      }
    } else {
      oled.setCursor(67, 34);
      oled.print(AP_SSID);
      oled.setCursor(67, 43);
      oled.print(AP_PASS);
    }
    oled.setCursor(67, 54);
    oled.print(bleClientConnected ? "BLE: Sync" : "BLE: Ready");
  } else {
    // PAGE 6: ON-DEVICE SETTINGS APP (Double-click / Up-Down = Scroll, Single-click = Edit)
    drawOledHeader(6, true);
    static const char* const kLabels[13] = {
      "OLED Bri", "LED Bri", "LED Pwr", "React", "AutoCyc", "Saver",
      "SvrType", "Invert", "Flip180", "Header", "Toasts", "Input", "Touch"
    };
    static const char* const reactN[4] = { "Normal", "WithLED", "Dim30s", "Off60s" };
    static const char* const svrN[4]   = { "Mochi", "Faces", "Anim", "MixAnim" };
    static const char* const tchN[5]   = { "Pet", "Smart", "Power", "Scene", "Page" };
    int top = constrain((int)oledSetIdx - 1, 0, 9);
    oled.setFont(NULL);
    oled.setTextSize(1);

    for (int r = 0; r < 4; r++) {
      int idx = top + r;
      int ry = 16 + r * 12;
      bool sel = (idx == oledSetIdx);
      char val[16] = "";
      switch (idx) {
        case 0: snprintf(val, sizeof(val), "%d%%", (int)roundf(oledContrast * 100.0f / 255.0f)); break;
        case 1: snprintf(val, sizeof(val), "%u%%", briPct); break;
        case 2: snprintf(val, sizeof(val), "%s", powerOn ? "ON" : "OFF"); break;
        case 3: snprintf(val, sizeof(val), "%s", reactN[oledReact]); break;
        case 4: if (oledCycleSec == 0) snprintf(val, sizeof(val), "Off"); else snprintf(val, sizeof(val), "%us", oledCycleSec); break;
        case 5: if (oledSaverSec == 0) snprintf(val, sizeof(val), "Off"); else if (oledSaverSec < 60) snprintf(val, sizeof(val), "%us", oledSaverSec); else snprintf(val, sizeof(val), "%um", oledSaverSec / 60); break;
        case 6: snprintf(val, sizeof(val), "%s", svrN[oledSaverKind]); break;
        case 7: snprintf(val, sizeof(val), "%s", oledInv ? "On" : "Off"); break;
        case 8: snprintf(val, sizeof(val), "%s", oledFlip ? "On" : "Off"); break;
        case 9: snprintf(val, sizeof(val), "%s", oledHdr ? "Show" : "Hide"); break;
        case 10: snprintf(val, sizeof(val), "%s", oledToasts ? "On" : "Off"); break;
        case 11: snprintf(val, sizeof(val), "%s", inputMode == 0 ? "Joy" : "Btn"); break;
        case 12: snprintf(val, sizeof(val), "%s", touchEn ? tchN[touchSingle] : "Off"); break;
      }
      if (sel) {
        oled.fillRoundRect(2, ry, 120, 11, 2, SSD1306_WHITE);
        oled.setTextColor(SSD1306_BLACK);
      } else {
        oled.setTextColor(SSD1306_WHITE);
      }
      oled.setCursor(5, ry + 2);
      oled.print(kLabels[idx]);
      int vw = (int)strlen(val) * 6;
      oled.setCursor(119 - vw, ry + 2);
      oled.print(val);
    }
    oled.setTextColor(SSD1306_WHITE);
    // Minimal scrollbar
    oled.drawFastVLine(125, 16, 46, SSD1306_WHITE);
    int thumbY = 16 + (oledSetIdx * 36) / 12;
    oled.fillRect(124, thumbY, 3, 10, SSD1306_WHITE);
  }

  // Brief HUD toast pill on changes
  if (oledToasts && now < oledToastUntil && oledToastTxt[0]) {
    oled.setFont(NULL);
    oled.setTextSize(1);
    int tw = (int)strlen(oledToastTxt) * 6;
    int bw = min(120, tw + 12);
    int bx = (128 - bw) / 2;
    oled.fillRoundRect(bx - 1, 49, bw + 2, 14, 4, SSD1306_BLACK);
    oled.fillRoundRect(bx, 50, bw, 12, 3, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    oled.setCursor(bx + (bw - tw) / 2, 52);
    oled.print(oledToastTxt);
  }

  sh1106Flush();
}

void loop() {
  server.handleClient();
  webSocket.loop();
  handleUdpSync();
  updateEffects();
  flushNvsIfNeeded();
  handleBleLoop();
  handleJoystick();
  handleTouch();
  updateOLED();

  static unsigned long lastSecTick = 0;
  static uint8_t batTick = 0;
  if (millis() - lastSecTick >= 1000) {
    lastSecTick = millis();
    checkClockAutomations();
    batTick++;
    if (batOk && (batTick % 3 == 0)) updateBattery();
    else if (!batOk && (batTick % 15 == 0) && !(inputMode == 0 && joyConnected)) setupBattery();
    if (WiFi.status() != WL_CONNECTED && millis() - lastWifiProbeMs > 15000) {
      tryNextWifi();
    }
  }
}
