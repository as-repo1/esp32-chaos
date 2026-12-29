#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_ST7789.h>
#include "driver/gpio.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_private/brownout.h"
#include "tft_types.h"

__attribute__((constructor)) static void earlyPowerInit(void) {
  esp_brownout_disable();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
}

// ====================================================================
// PIN & NETWORK CONFIGURATION (ESP32-S3)
// ====================================================================
// Wi-Fi (override in gitignored credentials.h)
#if __has_include("credentials.h")
#include "credentials.h"
#else
static String wifiSsid = "YOUR_WIFI_SSID";
static String wifiPass = "YOUR_WIFI_PASSWORD";
#endif

// Joystick
static constexpr uint8_t DEFAULT_JOY_X_PIN  = 20;  // ADC2_CH9 (USB_D+ when OTG enabled)
static constexpr uint8_t DEFAULT_JOY_Y_PIN  = 21;  // NOTE: GPIO 21 has NO ADC on ESP32-S3 (digital fallback)
static constexpr uint8_t DEFAULT_JOY_SW_PIN = 47;  // Digital input (INPUT_PULLUP, active LOW)

// SPI TFT (CS, RST, A0/DC, SDA/MOSI, SCK)
static constexpr int8_t TFT_CS_PIN  = 38;
static constexpr int8_t TFT_RST_PIN = 39;
static constexpr int8_t TFT_A0_PIN  = 40;  // DC / RS
static constexpr int8_t TFT_SDA_PIN = 41;  // MOSI
static constexpr int8_t TFT_SCK_PIN = 42;  // SCLK

static constexpr uint32_t TFT_SPI_HZ = 8000000;  // 8 MHz (within ST7735S 15.15 MHz write spec)

// ====================================================================
// DISPLAY DRIVER STATE
// ====================================================================
static Adafruit_ST7735 tft35(&SPI, TFT_CS_PIN, TFT_A0_PIN, TFT_RST_PIN);
static Adafruit_ST7789 tft89(&SPI, TFT_CS_PIN, TFT_A0_PIN, TFT_RST_PIN);
static Adafruit_ST7735* swTft35 = nullptr;
static Adafruit_ST77xx* activeTft = nullptr;
static GFXcanvas16* canvas = nullptr;
static WebServer httpServer(80);
static bool usingSoftSpi = false;

static TftDriverMode drvMode = DRV_ST7735_BLACKTAB;
static uint8_t tftRotation = 2;
static uint16_t dispW = 128;
static uint16_t dispH = 160;

static uint8_t joyXPin  = DEFAULT_JOY_X_PIN;
static uint8_t joyYPin  = DEFAULT_JOY_Y_PIN;
static uint8_t joySwPin = DEFAULT_JOY_SW_PIN;

static JoyReading joy;
static bool lastSwRaw = HIGH;
static uint32_t lastDebounceMs = 0;
static uint32_t lastFrameMs = 0;
static uint32_t lastLogMs = 0;
static uint32_t lastRenderUs = 0;
static uint32_t lastWifiCheckMs = 0;
static bool wasWifiConnected = false;
static bool didInitialScan = false;
static uint8_t lastDisconnectReason = 0;
static String serialLine;

static const char* driverName(TftDriverMode mode) {
  switch (mode) {
    case DRV_ST7735_BLACKTAB: return "ST7735_128x160_BLACK";
    case DRV_ST7735_GREENTAB: return "ST7735_128x160_GREEN";
    case DRV_ST7735_REDTAB:   return "ST7735_128x160_RED";
    case DRV_ST7735_144:      return "ST7735_128x128";
    case DRV_ST7789_240:      return "ST7789_240x240";
    case DRV_ST7789_320:      return "ST7789_240x320";
  }
  return "UNKNOWN";
}

static void configureJoystickPins() {
  joy.hasAdcX = (digitalPinToAnalogChannel(joyXPin) >= 0);
  joy.hasAdcY = (digitalPinToAnalogChannel(joyYPin) >= 0);

  if (!joy.hasAdcX) {
    pinMode(joyXPin, INPUT);
  }
  if (!joy.hasAdcY) {
    pinMode(joyYPin, INPUT);
  }
  pinMode(joySwPin, INPUT_PULLUP);
  lastSwRaw = digitalRead(joySwPin);
  joy.swPressed = (lastSwRaw == LOW);

  Serial.printf("[JOY] X=GPIO%u (%s, adc_ch=%d) | Y=GPIO%u (%s, adc_ch=%d) | SW=GPIO%u (INPUT_PULLUP)\n",
                joyXPin, joy.hasAdcX ? "ADC" : "NO_ADC_DIGITAL_ONLY", digitalPinToAnalogChannel(joyXPin),
                joyYPin, joy.hasAdcY ? "ADC" : "NO_ADC_DIGITAL_ONLY", digitalPinToAnalogChannel(joyYPin),
                joySwPin);
  if (!joy.hasAdcY) {
    Serial.println("[WARN] ESP32-S3 GPIO 21 has NO SAR ADC channel! Y axis falls back to digitalRead(21).");
    Serial.println("[WARN] Move Y to an ADC1 pin (GPIO 1..10) for smooth analog Y readings, or send 'YPIN <gpio>'.");
  }
}

static void scanWifiNetworks() {
  Serial.println("[WIFI] Scanning 2.4 GHz networks...");
  int n = WiFi.scanNetworks(false, true);
  if (n <= 0) {
    Serial.printf("[WIFI] Scan returned %d networks\n", n);
    return;
  }
  Serial.printf("[WIFI] Found %d networks:\n", n);
  for (int i = 0; i < n; i++) {
    Serial.printf("  %2d: '%s' (%d dBm, ch %d, enc %d)\n",
                  i + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                  WiFi.channel(i), (int)WiFi.encryptionType(i));
  }
  WiFi.scanDelete();
}

static void startWifi() {
  static bool eventHooked = false;
  if (!eventHooked) {
    eventHooked = true;
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
      if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
        lastDisconnectReason = 0;
        Serial.printf("[WIFI] GOT_IP! SSID='%s' IP=%s RSSI=%d dBm\n",
                      wifiSsid.c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
      } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        lastDisconnectReason = info.wifi_sta_disconnected.reason;
        Serial.printf("[WIFI] DISCONNECTED reason=%u\n", lastDisconnectReason);
      }
    });
  }

  WiFi.persistent(false);
  WiFi.disconnect(true);
  delay(50);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_15dBm);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  wasWifiConnected = false;
  didInitialScan = false;
  lastWifiCheckMs = millis();
  Serial.printf("[WIFI] Connecting to '%s'...\n", wifiSsid.c_str());
}

static void handleHttpRoot() {
  char buf[384];
  snprintf(buf, sizeof(buf),
           "{\"chip\":\"%s\",\"wifi_connected\":%s,\"ssid\":\"%s\",\"ip\":\"%s\",\"rssi\":%d,"
           "\"joy\":{\"x_pin\":%u,\"x_raw\":%u,\"x_mv\":%lu,\"y_pin\":%u,\"y_adc\":%s,\"y_raw\":%u,\"y_dig\":%d,\"sw_pin\":%u,\"sw_pressed\":%s,\"sw_count\":%lu},"
           "\"tft\":{\"driver\":\"%s\",\"w\":%u,\"h\":%u,\"render_ms\":%.2f}}",
           ESP.getChipModel(),
           WiFi.isConnected() ? "true" : "false",
           wifiSsid.c_str(),
           WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "0.0.0.0",
           WiFi.isConnected() ? WiFi.RSSI() : 0,
           joyXPin, joy.rawX, (unsigned long)joy.mvX,
           joyYPin, joy.hasAdcY ? "true" : "false", joy.rawY, joy.digY,
           joySwPin, joy.swPressed ? "true" : "false", (unsigned long)joy.swCount,
           driverName(drvMode), dispW, dispH, lastRenderUs / 1000.0f);
  httpServer.send(200, "application/json", buf);
}

static void pollWifi() {
  bool connected = WiFi.isConnected();
  if (connected && !wasWifiConnected) {
    wasWifiConnected = true;
    Serial.printf("[WIFI] Connected! SSID='%s' IP=%s RSSI=%d dBm\n",
                  wifiSsid.c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else if (!connected && wasWifiConnected) {
    wasWifiConnected = false;
    Serial.println("[WIFI] Disconnected, reconnecting...");
  }

  uint32_t now = millis();
  if (!connected && !didInitialScan && now - lastWifiCheckMs > 6000) {
    didInitialScan = true;
    scanWifiNetworks();
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  }
  if (!connected && now - lastWifiCheckMs > 10000) {
    lastWifiCheckMs = now;
    Serial.printf("[WIFI] Still waiting for '%s' (status=%d, lastReason=%u)...\n",
                  wifiSsid.c_str(), (int)WiFi.status(), lastDisconnectReason);
  }
}

static void bbWriteByte(uint8_t val) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(TFT_SDA_PIN, (val >> i) & 1);
    delayMicroseconds(2);
    digitalWrite(TFT_SCK_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(TFT_SCK_PIN, LOW);
  }
}

static uint32_t bbReadReg(uint8_t cmd, uint8_t numBytes, bool dummyClock) {
  pinMode(TFT_CS_PIN, OUTPUT);
  pinMode(TFT_A0_PIN, OUTPUT);
  pinMode(TFT_SDA_PIN, OUTPUT);
  pinMode(TFT_SCK_PIN, OUTPUT);

  digitalWrite(TFT_SCK_PIN, LOW);
  digitalWrite(TFT_CS_PIN, LOW);
  digitalWrite(TFT_A0_PIN, LOW);  // Command
  bbWriteByte(cmd);

  pinMode(TFT_SDA_PIN, INPUT);
  digitalWrite(TFT_A0_PIN, HIGH);  // Data
  if (dummyClock) {
    delayMicroseconds(2);
    digitalWrite(TFT_SCK_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(TFT_SCK_PIN, LOW);
  }

  uint32_t res = 0;
  for (uint8_t b = 0; b < numBytes; b++) {
    uint8_t v = 0;
    for (int i = 7; i >= 0; i--) {
      delayMicroseconds(2);
      digitalWrite(TFT_SCK_PIN, HIGH);
      delayMicroseconds(1);
      v = (v << 1) | (digitalRead(TFT_SDA_PIN) ? 1 : 0);
      digitalWrite(TFT_SCK_PIN, LOW);
    }
    res = (res << 8) | v;
  }
  digitalWrite(TFT_CS_PIN, HIGH);
  pinMode(TFT_SDA_PIN, OUTPUT);
  return res;
}

static void probeTftHardware() {
  SPI.end();
  const int8_t pins[] = { TFT_CS_PIN, TFT_RST_PIN, TFT_A0_PIN, TFT_SDA_PIN, TFT_SCK_PIN };
  const char* names[] = { "CS(38)", "RST(39)", "A0(40)", "SDA(41)", "SCK(42)" };

  Serial.print("[PROBE] Pin PU/PD check: ");
  for (int i = 0; i < 5; i++) {
    gpio_reset_pin((gpio_num_t)pins[i]);
    pinMode(pins[i], INPUT_PULLUP);
    delayMicroseconds(50);
    int pu = digitalRead(pins[i]);
    pinMode(pins[i], INPUT_PULLDOWN);
    delayMicroseconds(50);
    int pd = digitalRead(pins[i]);
    Serial.printf("%s=%d/%d ", names[i], pu, pd);
  }
  Serial.println();

  // Hardware reset pulse
  pinMode(TFT_RST_PIN, OUTPUT);
  pinMode(TFT_CS_PIN, OUTPUT);
  digitalWrite(TFT_CS_PIN, HIGH);
  digitalWrite(TFT_RST_PIN, HIGH);
  delay(20);
  digitalWrite(TFT_RST_PIN, LOW);
  delay(20);
  digitalWrite(TFT_RST_PIN, HIGH);
  delay(150);

  uint32_t rddid = bbReadReg(0x04, 3, true);
  uint32_t rddst0 = bbReadReg(0x09, 4, true);
  uint32_t id1 = bbReadReg(0xDA, 1, false);
  uint32_t id2 = bbReadReg(0xDB, 1, false);
  uint32_t id3 = bbReadReg(0xDC, 1, false);
  uint32_t id4 = bbReadReg(0xD3, 3, true);

  // Send SWRESET(0x01) + SLPOUT(0x11) + DISPON(0x29) slowly and re-read RDDST(0x09)
  digitalWrite(TFT_CS_PIN, LOW);
  digitalWrite(TFT_A0_PIN, LOW);
  bbWriteByte(0x11);
  digitalWrite(TFT_CS_PIN, HIGH);
  delay(120);
  digitalWrite(TFT_CS_PIN, LOW);
  digitalWrite(TFT_A0_PIN, LOW);
  bbWriteByte(0x29);
  digitalWrite(TFT_CS_PIN, HIGH);
  delay(20);
  uint32_t rddst1 = bbReadReg(0x09, 4, true);

  Serial.printf("[PROBE] RDDID(04)=0x%06lX ID1..3=%02lX,%02lX,%02lX RDID4(D3)=0x%06lX RDDST(09)=0x%08lX->0x%08lX\n",
                (unsigned long)rddid, (unsigned long)id1, (unsigned long)id2, (unsigned long)id3,
                (unsigned long)id4, (unsigned long)rddst0, (unsigned long)rddst1);
}

static void runDisplayColorPattern() {
  if (!activeTft) return;
  uint32_t t0 = micros();
  const uint16_t colors[] = {
    ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_YELLOW, ST77XX_CYAN, ST77XX_MAGENTA
  };
  uint16_t bandH = dispH / 6;
  for (uint8_t i = 0; i < 6; i++) {
    uint16_t y = i * bandH;
    uint16_t h = (i == 5) ? (dispH - y) : bandH;
    activeTft->fillRect(0, y, dispW, h, colors[i]);
  }
  uint32_t dt = micros() - t0;
  Serial.printf("[TFT] Color bar self-test (%ux%u) rendered in %lu us (%.2f ms)\n",
                dispW, dispH, (unsigned long)dt, dt / 1000.0f);
  delay(400);
}

static void sendSt7735SafeInit(Adafruit_ST77xx* tft, TftDriverMode mode) {
  // Re-apply critical ST7735R power/color/display-on commands at TFT_SPI_HZ (8 MHz)
  // because Adafruit_ST77xx::commonInit() hardcodes 32 MHz (above ST7735S 15.15 MHz limit).
  tft->sendCommand(ST77XX_SWRESET);
  delay(150);
  tft->sendCommand(ST77XX_SLPOUT);
  delay(255);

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
  static const uint8_t madctlOther = 0xC8;

  tft->sendCommand(ST7735_FRMCTR1, frm1, sizeof(frm1));
  tft->sendCommand(ST7735_FRMCTR2, frm1, sizeof(frm1));
  tft->sendCommand(ST7735_FRMCTR3, frm3, sizeof(frm3));
  tft->sendCommand(ST7735_INVCTR,  inv,  sizeof(inv));
  tft->sendCommand(ST7735_PWCTR1,  pw1,  sizeof(pw1));
  tft->sendCommand(ST7735_PWCTR2,  pw2,  sizeof(pw2));
  tft->sendCommand(ST7735_PWCTR3,  pw3,  sizeof(pw3));
  tft->sendCommand(ST7735_PWCTR4,  pw4,  sizeof(pw4));
  tft->sendCommand(ST7735_PWCTR5,  pw5,  sizeof(pw5));
  tft->sendCommand(ST7735_VMCTR1,  vm1,  sizeof(vm1));
  tft->sendCommand(ST77XX_INVOFF);
  tft->sendCommand(ST77XX_MADCTL, (mode == DRV_ST7735_BLACKTAB) ? &madctlBlack : &madctlOther, 1);
  tft->sendCommand(ST77XX_COLMOD, col565, 1);
  delay(10);
  tft->sendCommand(ST77XX_NORON);
  delay(10);
  tft->sendCommand(ST77XX_DISPON);
  delay(100);
}

static uint32_t readTftStatusNonDestructive() {
  if (!usingSoftSpi) {
    SPI.end();
  }
  uint32_t st = bbReadReg(ST77XX_RDDST, 4, true);
  if (!usingSoftSpi) {
    SPI.begin(TFT_SCK_PIN, -1, TFT_SDA_PIN, -1);
  } else {
    pinMode(TFT_SDA_PIN, OUTPUT);
    pinMode(TFT_SCK_PIN, OUTPUT);
    digitalWrite(TFT_SCK_PIN, LOW);
  }
  return st;
}

static void initDisplay(TftDriverMode mode, uint8_t rot, bool forceSoftSpi = false) {
  drvMode = mode;
  tftRotation = rot & 0x03;
  usingSoftSpi = forceSoftSpi;

  SPI.end();
  if (!usingSoftSpi) {
    // Bind custom SPI pins (SCK=42, MOSI=41, CS handled by Adafruit_SPITFT on GPIO 38)
    SPI.begin(TFT_SCK_PIN, -1, TFT_SDA_PIN, -1);
  }

  if (usingSoftSpi && mode <= DRV_ST7735_144) {
    if (swTft35) {
      delete swTft35;
      swTft35 = nullptr;
    }
    swTft35 = new Adafruit_ST7735(TFT_CS_PIN, TFT_A0_PIN, TFT_SDA_PIN, TFT_SCK_PIN, TFT_RST_PIN);
    uint8_t tab = INITR_BLACKTAB;
    if (mode == DRV_ST7735_GREENTAB) tab = INITR_GREENTAB;
    else if (mode == DRV_ST7735_REDTAB) tab = INITR_REDTAB;
    else if (mode == DRV_ST7735_144) tab = INITR_144GREENTAB;
    swTft35->initR(tab);
    activeTft = swTft35;
  } else {
    switch (mode) {
      case DRV_ST7735_BLACKTAB:
        tft35.initR(INITR_BLACKTAB);
        activeTft = &tft35;
        break;
      case DRV_ST7735_GREENTAB:
        tft35.initR(INITR_GREENTAB);
        activeTft = &tft35;
        break;
      case DRV_ST7735_REDTAB:
        tft35.initR(INITR_REDTAB);
        activeTft = &tft35;
        break;
      case DRV_ST7735_144:
        tft35.initR(INITR_144GREENTAB);
        activeTft = &tft35;
        break;
      case DRV_ST7789_240:
        tft89.init(240, 240);
        activeTft = &tft89;
        break;
      case DRV_ST7789_320:
        tft89.init(240, 320);
        activeTft = &tft89;
        break;
    }
    activeTft->setSPISpeed(TFT_SPI_HZ);
    if (mode <= DRV_ST7735_144) {
      sendSt7735SafeInit(activeTft, mode);
    }
  }

  activeTft->setRotation(tftRotation);
  dispW = activeTft->width();
  dispH = activeTft->height();

  uint32_t postSt = readTftStatusNonDestructive();
  Serial.printf("[TFT] Initialized %s (%s) rot=%u (%ux%u) CS=%d RST=%d A0=%d SDA=%d SCK=%d @ %lu Hz | RDDST=0x%08lX\n",
                driverName(drvMode), usingSoftSpi ? "SW_SPI" : "HW_SPI",
                tftRotation, dispW, dispH,
                TFT_CS_PIN, TFT_RST_PIN, TFT_A0_PIN, TFT_SDA_PIN, TFT_SCK_PIN,
                (unsigned long)TFT_SPI_HZ, (unsigned long)postSt);

  // Expected ST7735S ready bits: BSTON(31), IFPF=5(22:20), SLPOUT(17), NORON(16), DISPON(10) -> 0x80530400
  if (!usingSoftSpi && mode <= DRV_ST7735_144 && (postSt & 0x80730400UL) != 0x80530400UL) {
    Serial.println("[WARN] HW SPI init did not latch expected ST7735 status (0x80530400); retrying with SW_SPI...");
    initDisplay(mode, rot, true);
    return;
  }

  if (canvas) {
    delete canvas;
    canvas = nullptr;
  }
  canvas = new GFXcanvas16(dispW, dispH);

  runDisplayColorPattern();
}

static void sampleJoystick() {
  if (joy.hasAdcX) {
    uint32_t sumRaw = 0;
    uint32_t sumMv = 0;
    for (int i = 0; i < 4; i++) {
      sumRaw += analogRead(joyXPin);
      sumMv += analogReadMilliVolts(joyXPin);
    }
    joy.rawX = sumRaw / 4;
    joy.mvX  = sumMv / 4;
  } else {
    int d = digitalRead(joyXPin);
    joy.rawX = d ? 4095 : 0;
    joy.mvX  = d ? 3300 : 0;
  }

  if (joy.hasAdcY) {
    uint32_t sumRaw = 0;
    uint32_t sumMv = 0;
    for (int i = 0; i < 4; i++) {
      sumRaw += analogRead(joyYPin);
      sumMv += analogReadMilliVolts(joyYPin);
    }
    joy.rawY = sumRaw / 4;
    joy.mvY  = sumMv / 4;
    joy.digY = (joy.rawY > 2048) ? HIGH : LOW;
  } else {
    joy.digY = digitalRead(joyYPin);
    joy.rawY = joy.digY ? 4095 : 0;
    joy.mvY  = joy.digY ? 3300 : 0;
  }

  bool rawSw = digitalRead(joySwPin);
  uint32_t now = millis();
  if (rawSw != lastSwRaw && (now - lastDebounceMs) > 25) {
    lastDebounceMs = now;
    lastSwRaw = rawSw;
    bool pressed = (rawSw == LOW);
    if (pressed && !joy.swPressed) {
      joy.swCount++;
      Serial.printf("[EVENT] SW PRESS #%lu (X=%u Y=%u)\n",
                    (unsigned long)joy.swCount, joy.rawX, joy.rawY);
    }
    joy.swPressed = pressed;
  }
}

static void renderHud() {
  if (!activeTft || !canvas) return;
  uint32_t t0 = micros();

  canvas->fillScreen(ST77XX_BLACK);

  // Header
  canvas->fillRect(0, 0, dispW, 15, 0x0320);  // Dark teal
  canvas->setTextSize(1);
  canvas->setTextColor(ST77XX_WHITE);
  canvas->setCursor(4, 4);
  canvas->print("S3 TFT+JOY");
  bool wifiUp = WiFi.isConnected();
  canvas->setCursor(dispW - 28, 4);
  canvas->setTextColor(wifiUp ? ST77XX_GREEN : ST77XX_YELLOW);
  canvas->print(wifiUp ? "WIFI" : "....");

  // Arena box for joystick crosshair
  int16_t boxX = 6;
  int16_t boxY = 18;
  int16_t boxW = dispW - 12;
  int16_t boxH = (dispH >= 200) ? 120 : 62;

  canvas->drawRect(boxX, boxY, boxW, boxH, 0x7BEF);
  int16_t cx = boxX + boxW / 2;
  int16_t cy = boxY + boxH / 2;
  canvas->drawFastHLine(boxX + 1, cy, boxW - 2, 0x39E7);
  canvas->drawFastVLine(cx, boxY + 1, boxH - 2, 0x39E7);

  // Map joystick 0..4095 into arena
  int16_t dotX = boxX + 4 + (int32_t)joy.rawX * (boxW - 9) / 4095;
  int16_t dotY;
  if (joy.hasAdcY) {
    dotY = boxY + 4 + (int32_t)joy.rawY * (boxH - 9) / 4095;
  } else {
    dotY = joy.digY ? (boxY + boxH - 8) : (boxY + 7);
  }

  uint16_t dotColor = joy.swPressed ? ST77XX_RED : ST77XX_CYAN;
  canvas->fillCircle(dotX, dotY, joy.swPressed ? 6 : 4, dotColor);
  canvas->drawCircle(dotX, dotY, 7, ST77XX_WHITE);

  // Telemetry readout (10px line step fits cleanly in 128x160)
  int16_t ty = boxY + boxH + 4;
  canvas->setCursor(4, ty);
  canvas->setTextColor(ST77XX_YELLOW);
  canvas->printf("X(%u): %4u %4lumV", joyXPin, joy.rawX, (unsigned long)joy.mvX);

  ty += 10;
  canvas->setCursor(4, ty);
  if (joy.hasAdcY) {
    canvas->setTextColor(ST77XX_GREEN);
    canvas->printf("Y(%u): %4u %4lumV", joyYPin, joy.rawY, (unsigned long)joy.mvY);
  } else {
    canvas->setTextColor(ST77XX_ORANGE);
    canvas->printf("Y(%u): DIG=%d NO_ADC", joyYPin, joy.digY);
  }

  ty += 10;
  canvas->setCursor(4, ty);
  canvas->setTextColor(joy.swPressed ? ST77XX_RED : ST77XX_WHITE);
  canvas->printf("SW(%u): %-5s #%lu", joySwPin, joy.swPressed ? "DOWN" : "UP",
                 (unsigned long)joy.swCount);

  ty += 10;
  canvas->setCursor(4, ty);
  canvas->setTextColor(wifiUp ? ST77XX_GREEN : ST77XX_YELLOW);
  canvas->printf("NET:%s", wifiSsid.c_str());

  ty += 10;
  canvas->setCursor(4, ty);
  if (wifiUp) {
    canvas->setTextColor(ST77XX_CYAN);
    canvas->printf("IP:%s", WiFi.localIP().toString().c_str());
  } else {
    canvas->setTextColor(ST77XX_YELLOW);
    canvas->printf("IP:connecting...");
  }

  ty += 10;
  canvas->setCursor(4, ty);
  canvas->setTextColor(0xAD55);
  canvas->printf("TFT:38/39/40/41/42");

  ty += 10;
  canvas->setCursor(4, ty);
  canvas->setTextColor(0x7BEF);
  canvas->printf("%s %.1fms %ddBm",
                 (drvMode <= DRV_ST7735_144) ? "7735" : "7789",
                 lastRenderUs / 1000.0f,
                 wifiUp ? WiFi.RSSI() : 0);

  activeTft->drawRGBBitmap(0, 0, canvas->getBuffer(), dispW, dispH);
  lastRenderUs = micros() - t0;
}

static void printHelp() {
  Serial.println("\n--- Serial Commands ---");
  Serial.println("  STATUS           - Print hardware, pin, Wi-Fi, and ADC status");
  Serial.println("  TEST             - Run TFT color bar pattern & report timing");
  Serial.println("  PROBE            - Run TFT pin electrical & 3-wire SPI ID probe");
  Serial.println("  SCAN             - Scan 2.4 GHz Wi-Fi networks");
  Serial.println("  WIFI <ssid> <pw> - Connect to a different Wi-Fi network");
  Serial.println("  ST7735 / ST7735G / ST7735R / ST7735_144 / ST7789 / ST7789_320");
  Serial.println("  ROT <0..3>       - Set display rotation");
  Serial.println("  XPIN / YPIN / SWPIN <n> - Change joystick GPIO at runtime");
  Serial.println("-----------------------");
}

static void handleSerialCommand(String rawLine) {
  rawLine.trim();
  if (rawLine.isEmpty()) return;

  String upper = rawLine;
  upper.toUpperCase();

  if (upper == "HELP" || upper == "?") {
    printHelp();
  } else if (upper == "STATUS") {
    Serial.printf("[SYS] Chip=%s Rev=%d Flash=%uMB PSRAM=%uKB\n",
                  ESP.getChipModel(), ESP.getChipRevision(),
                  ESP.getFlashChipSize() / (1024 * 1024),
                  ESP.getPsramSize() / 1024);
    Serial.printf("[WIFI] Connected=%s SSID='%s' IP=%s RSSI=%d dBm\n",
                  WiFi.isConnected() ? "YES" : "NO", wifiSsid.c_str(),
                  WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "0.0.0.0",
                  WiFi.isConnected() ? WiFi.RSSI() : 0);
    Serial.printf("[TFT] Mode=%s Rot=%u Size=%ux%u Render=%.2fms\n",
                  driverName(drvMode), tftRotation, dispW, dispH, lastRenderUs / 1000.0f);
    configureJoystickPins();
  } else if (upper == "TEST") {
    runDisplayColorPattern();
  } else if (upper == "PROBE") {
    probeTftHardware();
    initDisplay(drvMode, tftRotation);
  } else if (upper == "SCAN") {
    scanWifiNetworks();
  } else if (upper.startsWith("WIFI ")) {
    String args = rawLine.substring(5);
    args.trim();
    int sp = args.indexOf(' ');
    if (sp > 0) {
      wifiSsid = args.substring(0, sp);
      wifiPass = args.substring(sp + 1);
      wifiPass.trim();
      startWifi();
    } else {
      Serial.println("[ERR] Usage: WIFI <ssid> <password>");
    }
  } else if (upper == "ST7735") {
    initDisplay(DRV_ST7735_BLACKTAB, tftRotation);
  } else if (upper == "ST7735G") {
    initDisplay(DRV_ST7735_GREENTAB, tftRotation);
  } else if (upper == "ST7735R") {
    initDisplay(DRV_ST7735_REDTAB, tftRotation);
  } else if (upper == "ST7735_144") {
    initDisplay(DRV_ST7735_144, tftRotation);
  } else if (upper == "ST7789") {
    initDisplay(DRV_ST7789_240, tftRotation);
  } else if (upper == "ST7789_320") {
    initDisplay(DRV_ST7789_320, tftRotation);
  } else if (upper == "SWSPI") {
    initDisplay(drvMode, tftRotation, true);
  } else if (upper == "HWSPI") {
    initDisplay(drvMode, tftRotation, false);
  } else if (upper.startsWith("ROT ")) {
    initDisplay(drvMode, upper.substring(4).toInt());
  } else if (upper.startsWith("XPIN ")) {
    joyXPin = (uint8_t)upper.substring(5).toInt();
    configureJoystickPins();
  } else if (upper.startsWith("YPIN ")) {
    joyYPin = (uint8_t)upper.substring(5).toInt();
    configureJoystickPins();
  } else if (upper.startsWith("SWPIN ")) {
    joySwPin = (uint8_t)upper.substring(6).toInt();
    configureJoystickPins();
  } else {
    Serial.printf("[ERR] Unknown command: %s (send HELP)\n", rawLine.c_str());
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println("\n==========================================");
  Serial.println("  ESP32-S3 TFT + Joystick + Wi-Fi Test");
  Serial.println("==========================================");
  Serial.printf("[SYS] Chip=%s Rev=%d Cores=%u Freq=%uMHz Flash=%uMB PSRAM=%uKB\n",
                ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
                ESP.getCpuFreqMHz(), ESP.getFlashChipSize() / (1024 * 1024),
                ESP.getPsramSize() / 1024);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  configureJoystickPins();
  probeTftHardware();
  initDisplay(DRV_ST7735_BLACKTAB, 2);
  startWifi();

  httpServer.on("/", HTTP_GET, handleHttpRoot);
  httpServer.begin();

  sampleJoystick();
  renderHud();
  printHelp();
}

void loop() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      handleSerialCommand(serialLine);
      serialLine = "";
    } else {
      serialLine += c;
    }
  }

  pollWifi();
  httpServer.handleClient();
  sampleJoystick();

  uint32_t now = millis();
  if (now - lastFrameMs >= 33) {  // ~30 FPS
    lastFrameMs = now;
    renderHud();
  }

  if (now - lastLogMs >= 500) {
    lastLogMs = now;
    if (joy.hasAdcY) {
      Serial.printf("[TELEM] X(%u)=%4u (%4lumV) | Y(%u)=%4u (%4lumV) | SW(%u)=%s (#%lu) | WIFI=%s | TFT=%.2fms\n",
                    joyXPin, joy.rawX, (unsigned long)joy.mvX,
                    joyYPin, joy.rawY, (unsigned long)joy.mvY,
                    joySwPin, joy.swPressed ? "DOWN" : "UP", (unsigned long)joy.swCount,
                    WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "WAIT",
                    lastRenderUs / 1000.0f);
    } else {
      Serial.printf("[TELEM] X(%u)=%4u (%4lumV) | Y(%u)=DIG:%d [NO_ADC] | SW(%u)=%s (#%lu) | WIFI=%s | TFT=%.2fms\n",
                    joyXPin, joy.rawX, (unsigned long)joy.mvX,
                    joyYPin, joy.digY,
                    joySwPin, joy.swPressed ? "DOWN" : "UP", (unsigned long)joy.swCount,
                    WiFi.isConnected() ? WiFi.localIP().toString().c_str() : "WAIT",
                    lastRenderUs / 1000.0f);
    }
  }
}
