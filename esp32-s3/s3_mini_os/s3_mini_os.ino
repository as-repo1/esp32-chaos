#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "driver/gpio.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_private/brownout.h"
#include "os_types.h"
#include "led_ctrl.h"

__attribute__((constructor)) static void earlyPowerInit(void) {
  esp_brownout_disable();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
}

// ====================================================================
// HARDWARE PINS (ESP32-S3-DevKitC-1 N16R8)
// ====================================================================
static constexpr uint8_t JOY_X_PIN  = 4;   // ADC1_CH3
static constexpr uint8_t JOY_Y_PIN  = 5;   // ADC1_CH4
static constexpr uint8_t JOY_SW_PIN = 47;  // INPUT_PULLUP (active LOW)

static constexpr int8_t TFT_CS_PIN  = 38;
static constexpr int8_t TFT_RST_PIN = 39;
static constexpr int8_t TFT_A0_PIN  = 40;  // DC / RS
static constexpr int8_t TFT_SDA_PIN = 41;  // MOSI
static constexpr int8_t TFT_SCK_PIN = 42;  // SCLK
static constexpr uint32_t TFT_SPI_HZ = 8000000;

// Wi-Fi + NTP (IST UTC+5:30) — override in gitignored credentials.h
#if __has_include("credentials.h")
#include "credentials.h"
#else
static String wifiSsid = "YOUR_WIFI_SSID";
static String wifiPass = "YOUR_WIFI_PASSWORD";
#endif
static constexpr long GMT_OFFSET_SEC = 19800;
static constexpr int  DAYLIGHT_OFFSET_SEC = 0;

// ====================================================================
// COLOR PALETTE (RGB565 Retro Desktop)
// ====================================================================
static constexpr uint16_t C_DESKTOP   = 0x0410;  // Classic teal #008080
static constexpr uint16_t C_WIN_BG    = 0xC618;  // Silver gray
static constexpr uint16_t C_BEVEL_HI  = 0xFFFF;  // White
static constexpr uint16_t C_BEVEL_LO  = 0x4208;  // Dark gray
static constexpr uint16_t C_TITLE_BG  = 0x0010;  // Navy blue
static constexpr uint16_t C_CLOSE_BG  = 0xC800;  // Red
static constexpr uint16_t C_BLACK     = 0x0000;
static constexpr uint16_t C_WHITE     = 0xFFFF;
static constexpr uint16_t C_YELLOW    = 0xFFE0;
static constexpr uint16_t C_CYAN      = 0x07FF;
static constexpr uint16_t C_GREEN     = 0x07E0;
static constexpr uint16_t C_RED       = 0xF800;
static constexpr uint16_t C_BLUE      = 0x001F;
static constexpr uint16_t C_ORANGE    = 0xFD20;
static constexpr uint16_t C_MAGENTA   = 0xF81F;

// ====================================================================
// DISPLAY, STORAGE & NETWORK OBJECTS
// ====================================================================
static Adafruit_ST7735 tft(&SPI, TFT_CS_PIN, TFT_A0_PIN, TFT_RST_PIN);
static GFXcanvas16* canvas = nullptr;
static WebServer httpServer(80);
static Preferences prefs;
static LedState led;

static uint8_t  tftRot = 3;      // 160x128 landscape default
static uint16_t dispW = 160;
static uint16_t dispH = 128;
static uint32_t lastRenderUs = 0;

// ====================================================================
// JOYSTICK MOUSE STATE
// ====================================================================
static uint16_t joyRawX = 2048, joyRawY = 2048;
static uint16_t joyCenterX = 2048, joyCenterY = 2048;
static bool joyInvX = false;
static bool joyInvY = false;
static uint8_t joyMountRot = 1;  // 0=0°, 1=90°, 2=180°, 3=270° mount offset relative to rot=0

static float curX = 80.0f, curY = 64.0f;
static bool swDown = false;
static bool swLastRaw = HIGH;
static uint32_t swDebounceMs = 0;
static uint32_t swPressStartMs = 0;
static bool swLongFired = false;
static bool clickEvent = false;
static bool longPressEvent = false;
static uint32_t clickCount = 0;

// ====================================================================
// MINI-OS APP STATE
// ====================================================================
static AppId activeApp = APP_DESKTOP;
static bool startMenuOpen = false;
static bool ctxMenuOpen = false;
static int16_t ctxX = 20, ctxY = 20;

// Paint canvas buffer (allocated in PSRAM)
static constexpr int16_t PAINT_MAX_W = 154;
static constexpr int16_t PAINT_MAX_H = 92;
static uint16_t* paintBuf = nullptr;
static uint16_t paintColor = C_RED;
static int16_t prevPaintX = -1, prevPaintY = -1;

// Breakout game state
static float ballX = 80, ballY = 76, ballVx = 1.6f, ballVy = -1.7f;
static float paddleX = 64;
static bool gameRunning = false;
static bool gameOver = false;
static uint16_t gameScore = 0;
static constexpr uint8_t BRICK_ROWS = 4;
static constexpr uint8_t BRICK_COLS = 8;
static uint8_t bricks[BRICK_ROWS][BRICK_COLS];

// Calculator state
static double calcAcc = 0.0;
static double calcCur = 0.0;
static char calcOp = 0;
static bool calcNewEntry = true;
static bool calcError = false;

static String serialLine;
static uint32_t lastFrameMs = 0;
static uint32_t lastLogMs = 0;
static bool ntpStarted = false;

// ====================================================================
// PERSISTENCE
// ====================================================================
static void saveSettings() {
  prefs.begin("s3_minios", false);
  prefs.putUChar("rot", tftRot);
  prefs.putBool("xinv", joyInvX);
  prefs.putBool("yinv", joyInvY);
  prefs.putUChar("jrot", joyMountRot & 0x03);
  prefs.putUChar("lmode", (uint8_t)led.mode);
  prefs.putUChar("lr", led.r);
  prefs.putUChar("lg", led.g);
  prefs.putUChar("lb", led.b);
  prefs.putUChar("lbr", led.brightness);
  prefs.end();
}

static void loadSettings() {
  prefs.begin("s3_minios", true);
  tftRot = prefs.getUChar("rot", 3) & 0x03;
  joyInvX = prefs.getBool("xinv", false);
  joyInvY = prefs.getBool("yinv", false);
  joyMountRot = prefs.getUChar("jrot", 1) & 0x03;
  led.mode = (LedMode)prefs.getUChar("lmode", LED_SOLID);
  led.r = prefs.getUChar("lr", 0);
  led.g = prefs.getUChar("lg", 180);
  led.b = prefs.getUChar("lb", 220);
  led.brightness = prefs.getUChar("lbr", 40);
  prefs.end();
}

// ====================================================================
// ST7735 SAFE INITIALIZATION (8 MHz)
// ====================================================================
static void sendSt7735SafeInit() {
  static const uint8_t frm1[] = { 0x01, 0x2C, 0x2D };
  static const uint8_t frm3[] = { 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D };
  static const uint8_t inv[]  = { 0x07 };
  static const uint8_t pw1[]  = { 0xA2, 0x02, 0x84 };
  static const uint8_t pw2[]  = { 0xC5 };
  static const uint8_t pw3[]  = { 0x0A, 0x00 };
  static const uint8_t pw4[]  = { 0x8A, 0x2A };
  static const uint8_t pw5[]  = { 0x8A, 0xEE };
  static const uint8_t vm1[]  = { 0x0E };
  static const uint8_t col565[] = { 0x05 };
  static const uint8_t madctlBlack = 0xC0;

  tft.sendCommand(ST77XX_SWRESET); delay(150);
  tft.sendCommand(ST77XX_SLPOUT);  delay(220);
  tft.sendCommand(ST7735_FRMCTR1, frm1, sizeof(frm1));
  tft.sendCommand(ST7735_FRMCTR2, frm1, sizeof(frm1));
  tft.sendCommand(ST7735_FRMCTR3, frm3, sizeof(frm3));
  tft.sendCommand(ST7735_INVCTR,  inv,  sizeof(inv));
  tft.sendCommand(ST7735_PWCTR1,  pw1,  sizeof(pw1));
  tft.sendCommand(ST7735_PWCTR2,  pw2,  sizeof(pw2));
  tft.sendCommand(ST7735_PWCTR3,  pw3,  sizeof(pw3));
  tft.sendCommand(ST7735_PWCTR4,  pw4,  sizeof(pw4));
  tft.sendCommand(ST7735_PWCTR5,  pw5,  sizeof(pw5));
  tft.sendCommand(ST7735_VMCTR1,  vm1,  sizeof(vm1));
  tft.sendCommand(ST77XX_INVOFF);
  tft.sendCommand(ST77XX_MADCTL, &madctlBlack, 1);
  tft.sendCommand(ST77XX_COLMOD, col565, 1);
  delay(10);
  tft.sendCommand(ST77XX_NORON);
  delay(10);
  tft.sendCommand(ST77XX_DISPON);
  delay(80);
}

static void initDisplay(uint8_t rot) {
  tftRot = rot & 0x03;
  SPI.end();
  SPI.begin(TFT_SCK_PIN, -1, TFT_SDA_PIN, -1);
  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(TFT_SPI_HZ);
  sendSt7735SafeInit();
  tft.setRotation(tftRot);

  dispW = tft.width();
  dispH = tft.height();
  curX = dispW * 0.5f;
  curY = dispH * 0.5f;

  if (canvas) {
    delete canvas;
    canvas = nullptr;
  }
  canvas = new GFXcanvas16(dispW, dispH);
  Serial.printf("[TFT] ST7735 ready rot=%u (%ux%u) @ %lu Hz\n",
                tftRot, dispW, dispH, (unsigned long)TFT_SPI_HZ);
}

// ====================================================================
// JOYSTICK CALIBRATION & INPUT
// ====================================================================
static void calibrateJoystick() {
  uint32_t sx = 0, sy = 0;
  for (int i = 0; i < 16; i++) {
    sx += analogRead(JOY_X_PIN);
    sy += analogRead(JOY_Y_PIN);
    delay(4);
  }
  uint16_t cx = sx / 16;
  uint16_t cy = sy / 16;
  joyCenterX = (cx > 1100 && cx < 3000) ? cx : 2048;
  joyCenterY = (cy > 1100 && cy < 3000) ? cy : 2048;
  Serial.printf("[JOY] Calibrated center X=%u Y=%u (raw %u,%u)\n", joyCenterX, joyCenterY, cx, cy);
}

static float axisNormalized(uint16_t raw, uint16_t center, bool invert) {
  int32_t diff = (int32_t)raw - (int32_t)center;
  if (abs(diff) < 170) return 0.0f;  // deadzone
  float span = (diff > 0) ? max<int32_t>(4095 - center, 400) : max<int32_t>(center, 400);
  float norm = constrain((float)diff / span, -1.0f, 1.0f);
  if (invert) norm = -norm;
  return norm;
}

// Maps raw joystick axes through physical mount offset and active ST7735 tftRot
static void getRotatedJoystick(float& sx, float& sy) {
  float ax = axisNormalized(joyRawX, joyCenterX, joyInvX);
  float ay = axisNormalized(joyRawY, joyCenterY, joyInvY);

  float bx, by;
  switch (joyMountRot & 0x03) {
    case 0:  bx =  ax; by =  ay; break;
    case 1:  bx =  ay; by = -ax; break;
    case 2:  bx = -ax; by = -ay; break;
    default: bx = -ay; by =  ax; break;
  }

  // Matches Adafruit_ST7735::setRotation(tftRot) screen axes
  switch (tftRot & 0x03) {
    case 0:  sx =  bx; sy =  by; break;
    case 1:  sx =  by; sy = -bx; break;
    case 2:  sx = -bx; sy = -by; break;
    default: sx = -by; sy =  bx; break;
  }
}

static void updateJoystick() {
  uint32_t sx = 0, sy = 0;
  for (int i = 0; i < 4; i++) {
    sx += analogRead(JOY_X_PIN);
    sy += analogRead(JOY_Y_PIN);
  }
  joyRawX = sx / 4;
  joyRawY = sy / 4;

  float nx, ny;
  getRotatedJoystick(nx, ny);

  // Quadratic curve: fine control near center, brisk sweep at full tilt
  float vx = (nx >= 0 ? 1.0f : -1.0f) * nx * nx * 4.8f;
  float vy = (ny >= 0 ? 1.0f : -1.0f) * ny * ny * 4.8f;
  curX = constrain(curX + vx, 0.0f, (float)(dispW - 2));
  curY = constrain(curY + vy, 0.0f, (float)(dispH - 2));

  clickEvent = false;
  longPressEvent = false;
  uint32_t now = millis();
  bool rawSw = digitalRead(JOY_SW_PIN);

  if (rawSw != swLastRaw && (now - swDebounceMs) > 25) {
    swDebounceMs = now;
    swLastRaw = rawSw;
    if (rawSw == LOW) {
      swDown = true;
      swPressStartMs = now;
      swLongFired = false;
    } else {
      if (swDown && !swLongFired) {
        clickEvent = true;
        clickCount++;
        triggerLedFlash(led, 255, 255, 255, 55);
      }
      swDown = false;
    }
  }
  if (swDown && !swLongFired && (now - swPressStartMs) > 580) {
    swLongFired = true;
    longPressEvent = true;
    triggerLedFlash(led, 255, 160, 0, 90);
  }
}

// ====================================================================
// WIFI + NTP + HTTP STATUS
// ====================================================================
static void startWifi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_15dBm);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  Serial.printf("[WIFI] Connecting to '%s'...\n", wifiSsid.c_str());
}

static void pollWifiNtp() {
  if (WiFi.isConnected() && !ntpStarted) {
    ntpStarted = true;
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, "pool.ntp.org", "time.google.com");
    Serial.printf("[WIFI] Connected IP=%s RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
}

static void handleHttpRoot() {
  char buf[384];
  snprintf(buf, sizeof(buf),
           "{\"os\":\"S3-MiniOS\",\"chip\":\"%s\",\"ip\":\"%s\",\"rssi\":%d,"
           "\"app\":%u,\"cursor\":[%d,%d],\"joy_raw\":[%u,%u],\"clicks\":%lu,"
           "\"led\":{\"mode\":\"%s\",\"rgb\":[%u,%u,%u],\"bright\":%u}}",
           ESP.getChipModel(),
           WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "0.0.0.0",
           WiFi.isConnected() ? WiFi.RSSI() : 0,
           (unsigned)activeApp, (int)curX, (int)curY, joyRawX, joyRawY,
           (unsigned long)clickCount,
           ledModeName(led.mode), led.outR, led.outG, led.outB, led.brightness);
  httpServer.send(200, "application/json", buf);
}

// ====================================================================
// UI DRAWING HELPERS
// ====================================================================
static inline bool hitRect(int16_t px, int16_t py, int16_t x, int16_t y, int16_t w, int16_t h) {
  return (px >= x && px < x + w && py >= y && py < y + h);
}

static void drawBevelPanel(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t fill, bool sunken = false) {
  canvas->fillRect(x, y, w, h, fill);
  uint16_t tl = sunken ? C_BEVEL_LO : C_BEVEL_HI;
  uint16_t br = sunken ? C_BEVEL_HI : C_BEVEL_LO;
  canvas->drawFastHLine(x, y, w - 1, tl);
  canvas->drawFastVLine(x, y, h - 1, tl);
  canvas->drawFastHLine(x, y + h - 1, w, br);
  canvas->drawFastVLine(x + w - 1, y, h, br);
}

static void drawButton(int16_t x, int16_t y, int16_t w, int16_t h, const char* label,
                       uint16_t bg = C_WIN_BG, uint16_t fg = C_BLACK, bool active = false) {
  bool hovered = hitRect((int16_t)curX, (int16_t)curY, x, y, w, h);
  drawBevelPanel(x, y, w, h, active ? 0x9E5E : bg, active);
  if (hovered) {
    canvas->drawRect(x + 1, y + 1, w - 2, h - 2, C_YELLOW);
  }
  canvas->setTextSize(1);
  canvas->setTextColor(fg);
  int16_t tw = strlen(label) * 6;
  canvas->setCursor(x + max(2, (w - tw) / 2), y + max(1, (h - 8) / 2));
  canvas->print(label);
}

static void drawCursor(int16_t x, int16_t y) {
  static const uint8_t curShape[10] = {
    0b10000000,
    0b11000000,
    0b10100000,
    0b10010000,
    0b10001000,
    0b10000100,
    0b10011100,
    0b10100000,
    0b11000000,
    0b00000000
  };
  static const uint8_t curFill[10] = {
    0b00000000,
    0b01000000,
    0b01100000,
    0b01110000,
    0b01111000,
    0b01111100,
    0b01100000,
    0b01000000,
    0b00000000,
    0b00000000
  };
  for (int row = 0; row < 10; row++) {
    for (int col = 0; col < 8; col++) {
      if (x + col >= dispW || y + row >= dispH) continue;
      if (curFill[row] & (0x80 >> col)) {
        canvas->drawPixel(x + col, y + row, swDown ? C_YELLOW : C_WHITE);
      } else if (curShape[row] & (0x80 >> col)) {
        canvas->drawPixel(x + col, y + row, C_BLACK);
      }
    }
  }
}

static void drawTaskbar() {
  int16_t tbY = dispH - 16;
  drawBevelPanel(0, tbY, dispW, 16, C_WIN_BG, false);
  drawButton(2, tbY + 2, 32, 12, "V-OS", C_WIN_BG, C_BLACK, startMenuOpen);

  // Active app pill
  const char* appName = "Desktop";
  if (activeApp == APP_LED)   appName = "LED";
  if (activeApp == APP_PAINT) appName = "Paint";
  if (activeApp == APP_GAME)  appName = "Bricks";
  if (activeApp == APP_CALC)  appName = "Calc";
  if (activeApp == APP_SYS)   appName = "SysInfo";
  drawBevelPanel(36, tbY + 2, dispW - 92, 12, 0xAD55, true);
  canvas->setTextColor(C_BLACK);
  canvas->setCursor(40, tbY + 4);
  canvas->print(appName);

  // Tray: LED dot + WiFi dot + Clock
  int16_t trayX = dispW - 54;
  drawBevelPanel(trayX, tbY + 2, 52, 12, 0xAD55, true);
  uint16_t ledCol565 = tft.color565(min<int>(255, led.outR * 3), min<int>(255, led.outG * 3), min<int>(255, led.outB * 3));
  canvas->fillCircle(trayX + 6, tbY + 8, 3, (led.mode == LED_OFF) ? C_BEVEL_LO : ledCol565);
  canvas->fillCircle(trayX + 14, tbY + 8, 2, WiFi.isConnected() ? C_GREEN : C_ORANGE);

  struct tm tmNow;
  char timeStr[8];
  if (getLocalTime(&tmNow, 0)) {
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d", tmNow.tm_hour, tmNow.tm_min);
  } else {
    uint32_t mins = (millis() / 60000) % 60;
    uint32_t secs = (millis() / 1000) % 60;
    snprintf(timeStr, sizeof(timeStr), "%02lu:%02lu", (unsigned long)mins, (unsigned long)secs);
  }
  canvas->setTextColor(C_BLACK);
  canvas->setCursor(trayX + 19, tbY + 4);
  canvas->print(timeStr);

  if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, 2, tbY + 2, 32, 12)) {
    startMenuOpen = !startMenuOpen;
    ctxMenuOpen = false;
    clickEvent = false;
  }
}

// ====================================================================
// APP LAUNCHERS & RESETTERS
// ====================================================================
static void initBreakout() {
  for (int r = 0; r < BRICK_ROWS; r++)
    for (int c = 0; c < BRICK_COLS; c++)
      bricks[r][c] = 1;
  paddleX = (dispW - 28) * 0.5f;
  ballX = dispW * 0.5f;
  ballY = dispH - 42;
  ballVx = 1.5f;
  ballVy = -1.7f;
  gameScore = 0;
  gameRunning = true;
  gameOver = false;
}

static void initPaintBuffer() {
  if (!paintBuf) {
    paintBuf = (uint16_t*)ps_malloc(PAINT_MAX_W * PAINT_MAX_H * sizeof(uint16_t));
  }
  if (paintBuf) {
    for (int i = 0; i < PAINT_MAX_W * PAINT_MAX_H; i++) paintBuf[i] = C_WHITE;
  }
  prevPaintX = -1;
  prevPaintY = -1;
}

static void openApp(AppId app) {
  startMenuOpen = false;
  ctxMenuOpen = false;
  activeApp = app;
  if (app == APP_GAME) initBreakout();
  if (app == APP_PAINT && !paintBuf) initPaintBuffer();
}

// Returns true if window [X] close button was clicked
static bool drawAppWindowChrome(const char* title) {
  int16_t winH = dispH - 18;
  drawBevelPanel(1, 1, dispW - 2, winH, C_WIN_BG, false);
  canvas->fillRect(3, 3, dispW - 6, 13, C_TITLE_BG);
  canvas->setTextColor(C_WHITE);
  canvas->setCursor(6, 5);
  canvas->print(title);

  int16_t xBtn = dispW - 16;
  drawButton(xBtn, 4, 12, 11, "X", C_CLOSE_BG, C_WHITE, false);
  if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, xBtn, 4, 12, 11)) {
    clickEvent = false;
    activeApp = APP_DESKTOP;
    return true;
  }
  return false;
}

// ====================================================================
// DESKTOP & MENUS
// ====================================================================
static void renderDesktop() {
  canvas->fillRect(0, 0, dispW, dispH - 16, C_DESKTOP);

  struct DeskIcon { const char* name; AppId app; uint16_t col; };
  static const DeskIcon icons[] = {
    { "LED",   APP_LED,   C_MAGENTA },
    { "Paint", APP_PAINT, C_RED     },
    { "Game",  APP_GAME,  C_ORANGE  },
    { "Calc",  APP_CALC,  C_BLUE    },
    { "Sys",   APP_SYS,   C_GREEN   }
  };

  int16_t cols = (dispW >= 150) ? 3 : 2;
  int16_t cellW = (dispW - 12) / cols;
  int16_t cellH = 44;

  for (int i = 0; i < 5; i++) {
    int16_t col = i % cols;
    int16_t row = i / cols;
    int16_t ix = 6 + col * cellW;
    int16_t iy = 8 + row * cellH;
    int16_t boxX = ix + (cellW - 26) / 2;
    bool hov = hitRect((int16_t)curX, (int16_t)curY, ix + 2, iy, cellW - 4, cellH - 2);

    if (hov && !startMenuOpen && !ctxMenuOpen) {
      canvas->fillRect(ix + 2, iy, cellW - 4, cellH - 2, 0x0290);
      canvas->drawRect(ix + 2, iy, cellW - 4, cellH - 2, C_CYAN);
    }

    drawBevelPanel(boxX, iy + 2, 26, 24, icons[i].col, false);
    // Mini icon art
    if (icons[i].app == APP_LED) {
      canvas->fillCircle(boxX + 13, iy + 14, 6, C_YELLOW);
      canvas->drawCircle(boxX + 13, iy + 14, 7, C_WHITE);
    } else if (icons[i].app == APP_PAINT) {
      canvas->drawLine(boxX + 6, iy + 20, boxX + 20, iy + 7, C_WHITE);
      canvas->fillCircle(boxX + 19, iy + 8, 3, C_CYAN);
    } else if (icons[i].app == APP_GAME) {
      canvas->fillRect(boxX + 5, iy + 7, 16, 4, C_YELLOW);
      canvas->fillCircle(boxX + 13, iy + 15, 2, C_WHITE);
      canvas->fillRect(boxX + 7, iy + 20, 12, 2, C_CYAN);
    } else if (icons[i].app == APP_CALC) {
      canvas->fillRect(boxX + 5, iy + 6, 16, 5, C_WHITE);
      canvas->fillRect(boxX + 5, iy + 13, 16, 9, 0xAD55);
    } else {
      canvas->drawRect(boxX + 6, iy + 7, 14, 14, C_WHITE);
      canvas->fillRect(boxX + 9, iy + 10, 8, 8, C_BLACK);
    }

    int16_t tw = strlen(icons[i].name) * 6;
    canvas->setTextColor(C_WHITE);
    canvas->setCursor(ix + (cellW - tw) / 2, iy + 29);
    canvas->print(icons[i].name);

    if (clickEvent && hov && !startMenuOpen && !ctxMenuOpen) {
      clickEvent = false;
      openApp(icons[i].app);
      return;
    }
  }

  if (longPressEvent && !startMenuOpen) {
    ctxMenuOpen = true;
    ctxX = constrain((int16_t)curX, 2, dispW - 76);
    ctxY = constrain((int16_t)curY, 2, dispH - 76);
    longPressEvent = false;
  }
}

static void renderStartAndContextMenus() {
  if (startMenuOpen) {
    int16_t mh = 86;
    int16_t my = dispH - 16 - mh;
    drawBevelPanel(2, my, 80, mh, C_WIN_BG, false);
    const char* items[] = { "LED Studio", "Paint", "Breakout", "Calculator", "Sys & Joy", "Calibrate" };
    for (int i = 0; i < 6; i++) {
      int16_t iy = my + 3 + i * 13;
      bool hov = hitRect((int16_t)curX, (int16_t)curY, 4, iy, 76, 12);
      if (hov) canvas->fillRect(4, iy, 76, 12, C_TITLE_BG);
      canvas->setTextColor(hov ? C_WHITE : C_BLACK);
      canvas->setCursor(8, iy + 2);
      canvas->print(items[i]);
      if (clickEvent && hov) {
        clickEvent = false;
        if (i < 5) openApp((AppId)(i + 1));
        else { calibrateJoystick(); startMenuOpen = false; }
        return;
      }
    }
    if (clickEvent) { startMenuOpen = false; clickEvent = false; }
  }

  if (ctxMenuOpen) {
    drawBevelPanel(ctxX, ctxY, 74, 56, C_WIN_BG, false);
    const char* cItems[] = { "Calibrate", "Rotate", "LED Toggle", "Close" };
    for (int i = 0; i < 4; i++) {
      int16_t iy = ctxY + 3 + i * 13;
      bool hov = hitRect((int16_t)curX, (int16_t)curY, ctxX + 2, iy, 70, 12);
      if (hov) canvas->fillRect(ctxX + 2, iy, 70, 12, C_TITLE_BG);
      canvas->setTextColor(hov ? C_WHITE : C_BLACK);
      canvas->setCursor(ctxX + 6, iy + 2);
      canvas->print(cItems[i]);
      if (clickEvent && hov) {
        clickEvent = false;
        ctxMenuOpen = false;
        if (i == 0) calibrateJoystick();
        else if (i == 1) { initDisplay((tftRot + 1) & 0x03); saveSettings(); }
        else if (i == 2) {
          led.mode = (led.mode == LED_OFF) ? LED_SOLID : LED_OFF;
          saveSettings();
        }
        return;
      }
    }
    if (clickEvent) { ctxMenuOpen = false; clickEvent = false; }
  }
}

// ====================================================================
// APP 1: LED STUDIO (GPIO 48)
// ====================================================================
static void renderLedApp() {
  if (drawAppWindowChrome("LED Studio (IO48)")) return;
  if (longPressEvent) { longPressEvent = false; activeApp = APP_DESKTOP; return; }

  // Mode buttons
  static const LedMode modes[] = { LED_SOLID, LED_BREATHE, LED_RAINBOW, LED_CURSOR, LED_WIFI, LED_OFF };
  int16_t bw = (dispW - 14) / 3;
  for (int i = 0; i < 6; i++) {
    int16_t bx = 5 + (i % 3) * (bw + 2);
    int16_t by = 20 + (i / 3) * 16;
    drawButton(bx, by, bw, 14, ledModeName(modes[i]), C_WIN_BG, C_BLACK, led.mode == modes[i]);
    if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, bx, by, bw, 14)) {
      clickEvent = false;
      led.mode = modes[i];
      saveSettings();
    }
  }

  // Color presets
  struct Preset { uint8_t r, g, b; uint16_t c565; };
  static const Preset presets[] = {
    {255,  30,  30, C_RED},
    { 30, 255,  40, C_GREEN},
    { 30, 100, 255, C_BLUE},
    {  0, 220, 255, C_CYAN},
    {255,  30, 220, C_MAGENTA},
    {255, 190,   0, C_YELLOW},
    {255, 255, 255, C_WHITE}
  };
  canvas->setTextColor(C_BLACK);
  canvas->setCursor(6, 56);
  canvas->print("Color:");
  for (int i = 0; i < 7; i++) {
    int16_t sx = 6 + i * 21;
    int16_t sy = 66;
    drawBevelPanel(sx, sy, 18, 16, presets[i].c565, false);
    if (hitRect((int16_t)curX, (int16_t)curY, sx, sy, 18, 16)) {
      canvas->drawRect(sx, sy, 18, 16, C_BLACK);
      if (clickEvent) {
        clickEvent = false;
        led.r = presets[i].r; led.g = presets[i].g; led.b = presets[i].b;
        if (led.mode == LED_OFF || led.mode == LED_RAINBOW) led.mode = LED_SOLID;
        saveSettings();
      }
    }
  }

  // Brightness bar
  canvas->setCursor(6, 86);
  canvas->printf("Bright: %u%%", (unsigned)(led.brightness * 100 / 255));
  static const uint8_t brVals[] = { 15, 40, 100, 180 };
  static const char* brLbls[] = { "Low", "Med", "High", "Max" };
  int16_t lw = (dispW - 18) / 4;
  for (int i = 0; i < 4; i++) {
    int16_t bx = 5 + i * (lw + 2);
    drawButton(bx, 96, lw, 13, brLbls[i], C_WIN_BG, C_BLACK, led.brightness == brVals[i]);
    if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, bx, 96, lw, 13)) {
      clickEvent = false;
      led.brightness = brVals[i];
      saveSettings();
    }
  }
}

// ====================================================================
// APP 2: MINI PAINT
// ====================================================================
static void renderPaintApp() {
  if (drawAppWindowChrome("Paint (Hold SW)")) return;
  if (!paintBuf) initPaintBuffer();

  int16_t palY = 18;
  static const uint16_t swColors[] = { C_BLACK, C_RED, C_GREEN, C_BLUE, C_YELLOW, C_CYAN, C_MAGENTA };
  for (int i = 0; i < 7; i++) {
    int16_t sx = 4 + i * 16;
    drawBevelPanel(sx, palY, 14, 11, swColors[i], paintColor == swColors[i]);
    if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, sx, palY, 14, 11)) {
      clickEvent = false;
      paintColor = swColors[i];
    }
  }
  drawButton(dispW - 36, palY, 32, 11, "CLR", C_WIN_BG, C_BLACK);
  if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, dispW - 36, palY, 32, 11)) {
    clickEvent = false;
    initPaintBuffer();
  }

  int16_t cx = 3;
  int16_t cy = 31;
  int16_t cw = min<int16_t>(dispW - 6, PAINT_MAX_W);
  int16_t ch = min<int16_t>(dispH - 51, PAINT_MAX_H);

  // Draw inside paint buffer when SW held
  if (swDown && hitRect((int16_t)curX, (int16_t)curY, cx, cy, cw, ch)) {
    int16_t px = (int16_t)curX - cx;
    int16_t py = (int16_t)curY - cy;
    auto plot2 = [&](int16_t x, int16_t y) {
      for (int dy = 0; dy <= 1; dy++)
        for (int dx = 0; dx <= 1; dx++)
          if (x + dx >= 0 && x + dx < cw && y + dy >= 0 && y + dy < ch)
            paintBuf[(y + dy) * PAINT_MAX_W + (x + dx)] = paintColor;
    };
    if (prevPaintX >= 0) {
      int steps = max(abs(px - prevPaintX), abs(py - prevPaintY)) + 1;
      for (int s = 0; s <= steps; s++) {
        int16_t lx = prevPaintX + (px - prevPaintX) * s / steps;
        int16_t ly = prevPaintY + (py - prevPaintY) * s / steps;
        plot2(lx, ly);
      }
    } else {
      plot2(px, py);
    }
    prevPaintX = px;
    prevPaintY = py;
  } else {
    prevPaintX = -1;
    prevPaintY = -1;
  }

  // Blit paint buffer onto window
  drawBevelPanel(cx - 1, cy - 1, cw + 2, ch + 2, C_WHITE, true);
  if (paintBuf) {
    for (int16_t row = 0; row < ch; row++) {
      memcpy(canvas->getBuffer() + (cy + row) * dispW + cx,
             paintBuf + row * PAINT_MAX_W, cw * sizeof(uint16_t));
    }
  }
}

// ====================================================================
// APP 3: BREAKOUT GAME (Analog Joystick Controlled)
// ====================================================================
static void renderGameApp() {
  if (drawAppWindowChrome("Breakout")) return;
  if (longPressEvent) { longPressEvent = false; activeApp = APP_DESKTOP; return; }

  int16_t gx = 3, gy = 18, gw = dispW - 6, gh = dispH - 37;
  canvas->fillRect(gx, gy, gw, gh, C_BLACK);

  // Paddle controlled by rotated screen-horizontal joystick axis
  float nx, ny;
  getRotatedJoystick(nx, ny);
  paddleX = constrain(paddleX + nx * 4.2f, (float)(gx + 2), (float)(gx + gw - 30));

  if (clickEvent && !hitRect((int16_t)curX, (int16_t)curY, dispW - 16, 4, 12, 11)) {
    clickEvent = false;
    if (gameOver) initBreakout();
    else gameRunning = !gameRunning;
  }

  // Draw bricks
  int16_t bw = (gw - 10) / BRICK_COLS;
  static const uint16_t rowCols[BRICK_ROWS] = { C_RED, C_ORANGE, C_YELLOW, C_GREEN };
  int remaining = 0;
  for (int r = 0; r < BRICK_ROWS; r++) {
    for (int c = 0; c < BRICK_COLS; c++) {
      if (!bricks[r][c]) continue;
      remaining++;
      int16_t bx = gx + 5 + c * bw;
      int16_t by = gy + 12 + r * 8;
      canvas->fillRect(bx, by, bw - 2, 6, rowCols[r]);
      if (gameRunning && ballX >= bx - 2 && ballX <= bx + bw && ballY >= by - 2 && ballY <= by + 8) {
        bricks[r][c] = 0;
        ballVy = -ballVy;
        gameScore += 10;
        triggerLedFlash(led, 0, 255, 140, 60);
      }
    }
  }
  if (remaining == 0) initBreakout();

  // Physics
  int16_t padY = gy + gh - 8;
  if (gameRunning && !gameOver) {
    ballX += ballVx;
    ballY += ballVy;
    if (ballX <= gx + 2 || ballX >= gx + gw - 3) ballVx = -ballVx;
    if (ballY <= gy + 10) ballVy = -ballVy;
    if (ballY >= padY - 2 && ballY <= padY + 3 && ballX >= paddleX - 2 && ballX <= paddleX + 30) {
      ballVy = -fabsf(ballVy);
      float offset = (ballX - (paddleX + 14.0f)) / 14.0f;
      ballVx = constrain(offset * 2.4f, -2.4f, 2.4f);
    }
    if (ballY > gy + gh) {
      gameOver = true;
      gameRunning = false;
      triggerLedFlash(led, 255, 0, 0, 180);
    }
  }

  // HUD + Paddle + Ball
  canvas->setTextColor(C_WHITE);
  canvas->setCursor(gx + 4, gy + 2);
  canvas->printf("SCORE:%u", gameScore);
  canvas->fillRect((int16_t)paddleX, padY, 28, 4, C_CYAN);
  canvas->fillCircle((int16_t)ballX, (int16_t)ballY, 2, C_WHITE);

  if (gameOver) {
    canvas->setTextColor(C_RED);
    canvas->setCursor(gx + gw / 2 - 27, gy + gh / 2);
    canvas->print("GAME OVER");
    canvas->setTextColor(C_YELLOW);
    canvas->setCursor(gx + gw / 2 - 36, gy + gh / 2 + 10);
    canvas->print("Click Retry");
  }
}

// ====================================================================
// APP 4: CALCULATOR
// ====================================================================
static void renderCalcApp() {
  if (drawAppWindowChrome("Calculator")) return;
  if (longPressEvent) { longPressEvent = false; activeApp = APP_DESKTOP; return; }

  drawBevelPanel(6, 19, dispW - 12, 16, C_WHITE, true);
  char disp[24];
  if (calcError) snprintf(disp, sizeof(disp), "ERR");
  else snprintf(disp, sizeof(disp), "%.6g", calcCur);
  canvas->setTextColor(C_BLACK);
  canvas->setCursor(10, 23);
  canvas->print(disp);

  static const char* keys[16] = {
    "7", "8", "9", "/",
    "4", "5", "6", "*",
    "1", "2", "3", "-",
    "C", "0", "=", "+"
  };
  int16_t kw = (dispW - 18) / 4;
  int16_t kh = (dispH - 59) / 4;

  for (int i = 0; i < 16; i++) {
    int16_t kx = 6 + (i % 4) * (kw + 2);
    int16_t ky = 38 + (i / 4) * (kh + 1);
    bool isOp = (i % 4 == 3 || i == 12 || i == 14);
    drawButton(kx, ky, kw, kh, keys[i], isOp ? 0xAD55 : C_WIN_BG, C_BLACK);

    if (clickEvent && hitRect((int16_t)curX, (int16_t)curY, kx, ky, kw, kh)) {
      clickEvent = false;
      char k = keys[i][0];
      if (k >= '0' && k <= '9') {
        calcError = false;
        if (calcNewEntry) { calcCur = (k - '0'); calcNewEntry = false; }
        else if (fabs(calcCur) < 1e7) calcCur = calcCur * 10.0 + (k - '0');
      } else if (k == 'C') {
        calcAcc = 0; calcCur = 0; calcOp = 0; calcNewEntry = true; calcError = false;
      } else {
        if (calcOp && !calcNewEntry) {
          if (calcOp == '+') calcAcc += calcCur;
          else if (calcOp == '-') calcAcc -= calcCur;
          else if (calcOp == '*') calcAcc *= calcCur;
          else if (calcOp == '/') {
            if (calcCur == 0.0) calcError = true;
            else calcAcc /= calcCur;
          }
          calcCur = calcAcc;
        } else {
          calcAcc = calcCur;
        }
        calcOp = (k == '=') ? 0 : k;
        calcNewEntry = true;
      }
    }
  }
}

// ====================================================================
// APP 5: SYSTEM & JOYSTICK SETTINGS
// ====================================================================
static void renderSysApp() {
  if (drawAppWindowChrome("Sys & Joystick")) return;
  if (longPressEvent) { longPressEvent = false; activeApp = APP_DESKTOP; return; }

  canvas->setTextColor(C_BLACK);
  canvas->setCursor(6, 19);
  canvas->printf("ESP32-S3 16M/8M PSRAM");
  canvas->setCursor(6, 29);
  canvas->printf("IP: %s", WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "Connecting...");
  canvas->setCursor(6, 39);
  canvas->printf("Joy X(4):%u Y(5):%u", joyRawX, joyRawY);
  canvas->setCursor(6, 49);
  canvas->printf("Rot:%u Joy:%u  %.1fms", tftRot, (unsigned)(joyMountRot * 90), lastRenderUs / 1000.0f);

  int16_t bw = (dispW - 14) / 2;
  drawButton(5, 61, bw, 14, "Calibrate", C_WIN_BG, C_BLACK);
  drawButton(7 + bw, 61, bw, 14, "Rotate", C_WIN_BG, C_BLACK);
  drawButton(5, 78, bw, 14, joyInvX ? "X:Inv" : "X:Norm", C_WIN_BG, C_BLACK, joyInvX);
  drawButton(7 + bw, 78, bw, 14, joyInvY ? "Y:Inv" : "Y:Norm", C_WIN_BG, C_BLACK, joyInvY);

  char jrLbl[16];
  snprintf(jrLbl, sizeof(jrLbl), "JoyMount: %u deg", (unsigned)(joyMountRot * 90));
  drawButton(5, 95, dispW - 10, 14, jrLbl, C_WIN_BG, C_BLACK);

  if (clickEvent) {
    if (hitRect((int16_t)curX, (int16_t)curY, 5, 61, bw, 14)) {
      clickEvent = false; calibrateJoystick();
    } else if (hitRect((int16_t)curX, (int16_t)curY, 7 + bw, 61, bw, 14)) {
      clickEvent = false; initDisplay((tftRot + 1) & 0x03); saveSettings();
    } else if (hitRect((int16_t)curX, (int16_t)curY, 5, 78, bw, 14)) {
      clickEvent = false; joyInvX = !joyInvX; saveSettings();
    } else if (hitRect((int16_t)curX, (int16_t)curY, 7 + bw, 78, bw, 14)) {
      clickEvent = false; joyInvY = !joyInvY; saveSettings();
    } else if (hitRect((int16_t)curX, (int16_t)curY, 5, 95, dispW - 10, 14)) {
      clickEvent = false; joyMountRot = (joyMountRot + 1) & 0x03; saveSettings();
    }
  }
}

// ====================================================================
// SERIAL COMMANDS
// ====================================================================
static void handleSerial(String line) {
  line.trim();
  if (line.isEmpty()) return;
  String up = line;
  up.toUpperCase();

  if (up == "STATUS") {
    Serial.printf("[SYS] Chip=%s Flash=%uMB PSRAM=%uKB Rot=%u (%ux%u)\n",
                  ESP.getChipModel(), ESP.getFlashChipSize() / (1024 * 1024),
                  ESP.getPsramSize() / 1024, tftRot, dispW, dispH);
    Serial.printf("[JOY] X(4)=%u Y(5)=%u Ctr=(%u,%u) SW(47)=%s Inv=(%d,%d) MountRot=%u\n",
                  joyRawX, joyRawY, joyCenterX, joyCenterY,
                  swDown ? "DOWN" : "UP", joyInvX, joyInvY, (unsigned)(joyMountRot * 90));
    Serial.printf("[LED] Mode=%s RGB=(%u,%u,%u) Bright=%u\n",
                  ledModeName(led.mode), led.outR, led.outG, led.outB, led.brightness);
    Serial.printf("[WIFI] %s IP=%s RSSI=%d dBm\n",
                  WiFi.isConnected() ? "UP" : "WAIT",
                  WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "0.0.0.0",
                  WiFi.isConnected() ? WiFi.RSSI() : 0);
  } else if (up == "CAL") {
    calibrateJoystick();
  } else if (up == "XINV") {
    joyInvX = !joyInvX; saveSettings();
  } else if (up == "YINV") {
    joyInvY = !joyInvY; saveSettings();
  } else if (up == "SWAPXY") {
    joyMountRot = (joyMountRot + 1) & 0x03; saveSettings();
  } else if (up.startsWith("JOYROT ")) {
    joyMountRot = ((uint8_t)up.substring(7).toInt()) & 0x03; saveSettings();
  } else if (up.startsWith("ROT ")) {
    initDisplay((uint8_t)up.substring(4).toInt());
    saveSettings();
  } else if (up.startsWith("LED ")) {
    String arg = up.substring(4); arg.trim();
    if (arg == "OFF") led.mode = LED_OFF;
    else if (arg == "RAINBOW") led.mode = LED_RAINBOW;
    else if (arg == "BREATHE") led.mode = LED_BREATHE;
    else if (arg == "CURSOR") led.mode = LED_CURSOR;
    else if (arg == "WIFI") led.mode = LED_WIFI;
    else if (arg == "SOLID") led.mode = LED_SOLID;
    saveSettings();
  } else if (up == "HELP") {
    Serial.println("Commands: STATUS | CAL | ROT <0..3> | JOYROT <0..3> | XINV | YINV | SWAPXY | LED <SOLID|BREATHE|RAINBOW|CURSOR|WIFI|OFF>");
  }
}

// ====================================================================
// SETUP & LOOP
// ====================================================================
void setup() {
  Serial.begin(115200);
  delay(250);
  Serial.println("\n==========================================");
  Serial.println("  S3 Mini-OS (ST7735 + Joy Mouse + IO48)");
  Serial.println("==========================================");

  loadSettings();
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  pinMode(JOY_SW_PIN, INPUT_PULLUP);
  swLastRaw = digitalRead(JOY_SW_PIN);

  calibrateJoystick();
  initDisplay(tftRot);
  startWifi();

  httpServer.on("/", HTTP_GET, handleHttpRoot);
  httpServer.begin();
  triggerLedFlash(led, 0, 255, 200, 120);
}

void loop() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') { handleSerial(serialLine); serialLine = ""; }
    else serialLine += c;
  }

  pollWifiNtp();
  httpServer.handleClient();

  uint32_t now = millis();
  if (now - lastFrameMs >= 33) {
    lastFrameMs = now;
    uint32_t t0 = micros();

    updateJoystick();
    updateOnboardLed(led, curX / max<uint16_t>(dispW, 1), curY / max<uint16_t>(dispH, 1), WiFi.isConnected());

    if (canvas) {
      canvas->setTextSize(1);
      switch (activeApp) {
        case APP_DESKTOP: renderDesktop(); break;
        case APP_LED:     renderLedApp(); break;
        case APP_PAINT:   renderPaintApp(); break;
        case APP_GAME:    renderGameApp(); break;
        case APP_CALC:    renderCalcApp(); break;
        case APP_SYS:     renderSysApp(); break;
      }
      drawTaskbar();
      renderStartAndContextMenus();
      if (activeApp != APP_GAME || curY < 18 || curY >= dispH - 16 || startMenuOpen) {
        drawCursor((int16_t)curX, (int16_t)curY);
      }
      tft.drawRGBBitmap(0, 0, canvas->getBuffer(), dispW, dispH);
    }
    lastRenderUs = micros() - t0;
  }

  if (now - lastLogMs >= 2000) {
    lastLogMs = now;
    Serial.printf("[OS] App=%u Cur=(%d,%d) Joy=(%u,%u) SW=%s LED=%s WiFi=%s %.1fms\n",
                  (unsigned)activeApp, (int)curX, (int)curY, joyRawX, joyRawY,
                  swDown ? "DN" : "UP", ledModeName(led.mode),
                  WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "WAIT",
                  lastRenderUs / 1000.0f);
  }
}
