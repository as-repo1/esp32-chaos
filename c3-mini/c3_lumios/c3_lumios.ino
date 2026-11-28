#include "config.h"

// ====================================================================
// GLOBAL HARDWARE PIN CONFIGURATION & PERIPHERAL INSTANCES
// ====================================================================
PinConfig hwPins = DEFAULT_PINS;

void loadPinConfig() {
  Preferences pinPrefs;
  if (pinPrefs.begin("lumios_pins", true)) {
    hwPins.ledPin         = pinPrefs.getChar("led", DEFAULT_PINS.ledPin);
    hwPins.sonarTrig      = pinPrefs.getChar("trig", DEFAULT_PINS.sonarTrig);
    hwPins.sonarEcho      = pinPrefs.getChar("echo", DEFAULT_PINS.sonarEcho);
    hwPins.btnLeft        = pinPrefs.getChar("btn_l", DEFAULT_PINS.btnLeft);
    hwPins.btnRight       = pinPrefs.getChar("btn_r", DEFAULT_PINS.btnRight);
    hwPins.btnSelect      = pinPrefs.getChar("btn_sel", DEFAULT_PINS.btnSelect);
    hwPins.btnBle         = pinPrefs.getChar("btn_ble", DEFAULT_PINS.btnBle);
    hwPins.touchPin       = pinPrefs.getChar("touch", DEFAULT_PINS.touchPin);
    hwPins.servoPin       = pinPrefs.getChar("servo", DEFAULT_PINS.servoPin);
    hwPins.speakerPin     = pinPrefs.getChar("snd", DEFAULT_PINS.speakerPin);
    hwPins.oledSda        = pinPrefs.getChar("sda", DEFAULT_PINS.oledSda);
    hwPins.oledScl        = pinPrefs.getChar("scl", DEFAULT_PINS.oledScl);
    hwPins.internalRgbPin = pinPrefs.getChar("rgb", DEFAULT_PINS.internalRgbPin);
    pinPrefs.end();
    Serial.printf("[PINS] Loaded custom pinout from NVS: LED=%d, RGB=%d, Trig=%d, Echo=%d, Servo=%d, SDA=%d, SCL=%d\n",
                  hwPins.ledPin, hwPins.internalRgbPin, hwPins.sonarTrig, hwPins.sonarEcho, hwPins.servoPin, hwPins.oledSda, hwPins.oledScl);
  } else {
    hwPins = DEFAULT_PINS;
    Serial.println("[PINS] Using factory default GPIO pinout.");
  }
}

void savePinConfig() {
  Preferences pinPrefs;
  if (pinPrefs.begin("lumios_pins", false)) {
    pinPrefs.putChar("led", hwPins.ledPin);
    pinPrefs.putChar("trig", hwPins.sonarTrig);
    pinPrefs.putChar("echo", hwPins.sonarEcho);
    pinPrefs.putChar("btn_l", hwPins.btnLeft);
    pinPrefs.putChar("btn_r", hwPins.btnRight);
    pinPrefs.putChar("btn_sel", hwPins.btnSelect);
    pinPrefs.putChar("btn_ble", hwPins.btnBle);
    pinPrefs.putChar("touch", hwPins.touchPin);
    pinPrefs.putChar("servo", hwPins.servoPin);
    pinPrefs.putChar("snd", hwPins.speakerPin);
    pinPrefs.putChar("sda", hwPins.oledSda);
    pinPrefs.putChar("scl", hwPins.oledScl);
    pinPrefs.putChar("rgb", hwPins.internalRgbPin);
    pinPrefs.end();
    Serial.println("[PINS] Successfully saved custom GPIO pinout to NVS!");
  }
}

void resetPinConfig() {
  Preferences pinPrefs;
  if (pinPrefs.begin("lumios_pins", false)) {
    pinPrefs.clear();
    pinPrefs.end();
    Serial.println("[PINS] NVS custom pinout cleared. Resetting to factory defaults.");
  }
  hwPins = DEFAULT_PINS;
}

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
WebServer server(80);
WebSocketsServer webSocket(81);
BleKeyboard bleKeyboard("LumiOS Media Dial", "Espressif", 100);
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, I2C_SCL, I2C_SDA);
Preferences prefs;

// Streaming
bool isLiveStreaming = false;
unsigned long lastStreamPacketTime = 0;
volatile bool streamDirty = false;

// Lighting State
bool powerOn = true;
uint8_t brightness = 45;
uint8_t currentEffect = 1;
uint8_t effectSpeed = 60;
uint8_t redVal = 255;
uint8_t greenVal = 214;
uint8_t blueVal = 170;
uint8_t appliedBrightness = 255;

// Color Calibration & Order
String ledColorOrder = "GRB";
neoPixelType currentNeoType = NEO_GRB + NEO_KHZ800;
uint8_t calibR = 255;
uint8_t calibG = 195;
uint8_t calibB = 250;

// Sunrise Alarm
bool sunriseEnabled = false;
int sunriseHour = 7;
int sunriseMinute = 0;
bool sunriseTriggered = false;
unsigned long sunriseStartMs = 0;

// Dual Audio
float browserAudioLevel = 0.0f;
unsigned long lastBrowserAudio = 0;

const char* effectNames[NUM_EFFECTS] = {
  "Solid Ambient", "Rainbow Wave", "Matrix Rain", "Hyper Comet",
  "Fire & Lava", "Aurora Plasma", "Cyber Pulse", "Sound React",
  "Larson Scanner", "Supernova Strobe"
};

// Media Telemetry
String mediaApp = "spotify";
String mediaTitle = "Waiting for Media...";
String mediaArtist = "LumiOS Ready";
int mediaPos = 0;
int mediaDur = 0;
bool mediaPlaying = false;
unsigned long lastMediaUpdate = 0;
int scrollOffset = 0;
unsigned long lastScrollTime = 0;

// OLED Configuration
int oledMode = OLED_MODE_CLOCK;
int clockFace = 0;
int oledArtPos = 0;
int oledVisStyle = 1;
bool oledShowIcon = true;
bool oledShowProgress = true;
bool oledShowDivider = false;
bool oledInverted = false;
bool oledFlipped = false;
bool oledEnabled = true;
bool oledFound = false;
bool oledAutoSwitch = true;
uint8_t oledContrast = 255;
String oledCustomText = "LumiOS Smart Desk";
int bannerScrollOffset = 0;
unsigned long lastBannerScroll = 0;
unsigned long lastOledUpdate = 0;
unsigned long lastI2cDone = 0;

// Album Art Buffer
uint8_t currentAlbumArt[512];
int currentArtWidth = 64;
int currentArtHeight = 64;
bool hasAlbumArt = false;

// Live Synced Lyrics HUD
String lyricsLinePrev = "";
String lyricsLineCurr = "Waiting for Lyrics...";
String lyricsLineNext = "LumiOS Karaoke HUD";
float lyricsWipeProgress = 0.0f;
int lyricsTrackPosSec = 0;
int lyricsTrackDurSec = 0;

// 128x64 Video & GIF Player Frame Buffer (1024 bytes)
uint8_t oledVideoBuffer[1024];
bool oledVideoNewFrame = false;

// OSD Toasts
String osdMsg = "";
unsigned long osdUntil = 0;

// OS & Carousel Navigation State
int osState = OS_STATE_CAROUSEL;
int carouselIndex = 0;
int bleMode = BLE_MODE_MEDIA;
int settingsSelectIdx = 0;
int settingsCategory = SET_CAT_MAIN;
int settingsSubIdx = 0;
float carouselSlideOffset = 0.0f;

// IoT Hardware Device Profile & Self-Optimization (ESP32-C3 SuperMini)
HardwareProfile hwProfile = {
  .hasLeds = true,
  .ledCount = NUM_LEDS,
  .hasOled = false,
  .hasSonar = false,
  .hasServo = false,
  .hasSpeaker = false,
  .hasAudioOut = false,
  .numNavButtons = 0,
  .hasTouchButton = true,
  .hasBleButton = false
};

// Modular Service Manager
bool serviceLeds = true;
bool serviceBle = true;
bool serviceSensors = true;
bool serviceServo = true;
bool soundFxEnabled = true;
bool serviceWeb = true;

// Sensors & Actuators Telemetry State (Ultrasonic Radar & Air-Fader)
float sonarDistanceCm = 999.0f;
int servoAngle = 90;
int servoMode = SERVO_MODE_VOLUME;
bool gestureControlEnabled = true;
uint8_t airFaderMode = 0;       // 0 = OFF (Gestures), 1 = LED Brightness, 2 = Media Volume
bool presenceWakeEnabled = true;// Auto-wake OLED & LEDs on approach
uint16_t presenceDistanceCm = 65;// Detection radius in cm (default 65cm)
bool deskPresenceDetected = false;
unsigned long lastPresenceTime = 0;
bool displayDimmed = false;

// NVS Wear-Leveling Buffer Timer
bool settingsDirty = false;
unsigned long lastSettingsChange = 0;

void markSettingsDirty() {
  settingsDirty = true;
  lastSettingsChange = millis();
}

void checkNvsSaveTimer() {
  if (settingsDirty && (millis() - lastSettingsChange >= 2000)) {
    settingsDirty = false;
    prefs.putUChar("bri", brightness);
    prefs.putUChar("eff", currentEffect);
    prefs.putUChar("spd", effectSpeed);
    prefs.putUChar("r", redVal);
    prefs.putUChar("g", greenVal);
    prefs.putUChar("b", blueVal);
    prefs.putUChar("mode", bleMode);
    prefs.putBool("snd", soundFxEnabled);
    prefs.putBool("srv_led", serviceLeds);
    prefs.putBool("srv_ble", serviceBle);
    prefs.putBool("srv_sns", serviceSensors);
    prefs.putBool("srv_srv", serviceServo);
    prefs.putBool("srv_rgb", serviceRgbInternal);
    prefs.putUChar("rgb_mode", rgbInternalMode);
    prefs.putUChar("rgb_bri", rgbInternalBrightness);
    prefs.putUChar("rgb_r", rgbCustomR);
    prefs.putUChar("rgb_g", rgbCustomG);
    prefs.putUChar("rgb_b", rgbCustomB);
    prefs.putUChar("rgb_cidx", rgbCustomColorIdx);
    prefs.putUChar("contrast", oledContrast);
    prefs.putBool("inv", oledInverted);
    Serial.println("[NVS v2] Delayed buffered settings safely committed to flash!");
  }
}

// Network Multi-AP
bool mdnsStarted = false;
const char* const wifi_ssids[] = { "v20p", "ichaos" };
const char* const wifi_passwords[] = { "honululu", "honululu" };
const int numWifiNets = 2;
int currentWifiNet = 0;
bool staConnecting = false;
unsigned long lastStaProbe = 0;
unsigned long staProbeStart = 0;

// ====================================================================
// GRAPHIC BITMAPS (Modern 64x64 Album Art Jacket)
// ====================================================================
const unsigned char PROGMEM default_album_art_64[] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xfe, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0x7f, 0x82, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41,
  0xfa, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x5f, 0x2a, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x54, 0xda, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x5b,
  0xca, 0x3f, 0xa0, 0xff, 0xff, 0xff, 0xff, 0x53, 0xce, 0xbf, 0xbf, 0xff,
  0xff, 0xff, 0xff, 0x73, 0xca, 0x87, 0x87, 0xff, 0xff, 0xff, 0xff, 0x53,
  0xca, 0x83, 0x83, 0xff, 0xff, 0xff, 0xff, 0x53, 0xca, 0x83, 0x83, 0xff,
  0xff, 0xff, 0xff, 0x53, 0xca, 0xc7, 0xc7, 0xff, 0xff, 0xff, 0xff, 0x53,
  0xca, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x53, 0xca, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0x53, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50,
  0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0xe0, 0x07, 0x00, 0x00, 0x50,
  0x0a, 0x00, 0x00, 0x10, 0x08, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x0c,
  0x30, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x04, 0x20, 0x00, 0x00, 0x50,
  0x0a, 0x00, 0x00, 0x02, 0x40, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x01,
  0x80, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x50,
  0x0a, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x50, 0x0a, 0x00, 0x00, 0x01,
  0x80, 0x00, 0x02, 0x50, 0x0a, 0x00, 0x00, 0x01, 0x80, 0x00, 0x03, 0x50,
  0x0a, 0x00, 0x80, 0x01, 0x80, 0x80, 0x04, 0x50, 0x0a, 0x00, 0x40, 0x03,
  0x40, 0x40, 0x04, 0x50, 0x0a, 0x00, 0x20, 0x02, 0x00, 0x20, 0x08, 0x50,
  0x0a, 0x00, 0x10, 0x0c, 0x30, 0x10, 0x08, 0x50, 0x0a, 0x00, 0x08, 0x18,
  0x08, 0x08, 0x08, 0x50, 0x0a, 0x00, 0x04, 0xf0, 0x07, 0x04, 0x10, 0x50,
  0x0a, 0x00, 0x02, 0x20, 0x00, 0x02, 0x10, 0x50, 0x0a, 0x00, 0x01, 0x40,
  0x00, 0x01, 0x20, 0x50, 0x0a, 0x80, 0x00, 0x80, 0x80, 0x00, 0x20, 0x50,
  0x0a, 0x40, 0x00, 0x00, 0x41, 0x00, 0x20, 0x50, 0x0a, 0x20, 0x00, 0x00,
  0x22, 0x00, 0x40, 0x50, 0x0a, 0x10, 0x00, 0x00, 0x14, 0x00, 0x40, 0x50,
  0x0a, 0x08, 0x00, 0x00, 0x08, 0x00, 0x40, 0x50, 0x0a, 0x04, 0x00, 0x00,
  0x00, 0x00, 0x80, 0x50, 0x0a, 0x02, 0x00, 0x00, 0x00, 0x00, 0x80, 0x50,
  0x0a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0xca, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0x53, 0x0a, 0x08, 0x08, 0x10, 0x08, 0x10, 0x10, 0x50,
  0x0a, 0x06, 0x04, 0x08, 0x08, 0x10, 0x20, 0x50, 0xca, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0x53, 0x8a, 0x00, 0x02, 0x08, 0x10, 0x40, 0x80, 0x51,
  0x4a, 0x00, 0x01, 0x08, 0x10, 0x40, 0x00, 0x52, 0x3a, 0x80, 0x00, 0x04,
  0x10, 0x80, 0x00, 0x54, 0xca, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x5b,
  0x0e, 0x40, 0x00, 0x04, 0x10, 0x00, 0x01, 0x50, 0x0a, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x50, 0x8a, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x51,
  0x8a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x51, 0x8a, 0x01, 0x00, 0x00,
  0x00, 0x00, 0x80, 0x51, 0x8e, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x71,
  0x8a, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x51, 0x9a, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0x59, 0x2a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54,
  0xfa, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x5f, 0x82, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x41, 0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const unsigned char PROGMEM icon_spotify_10[] = {
  0x3c, 0x00, 0x42, 0x00, 0x81, 0x01, 0x19, 0x02, 
  0x65, 0x02, 0x19, 0x02, 0x81, 0x01, 0x42, 0x00, 
  0x3c, 0x00, 0x00, 0x00
};

const unsigned char PROGMEM icon_youtube_10[] = {
  0xfe, 0x00, 0x01, 0x01, 0x19, 0x01, 0x39, 0x01, 
  0x79, 0x01, 0x39, 0x01, 0x19, 0x01, 0x01, 0x01, 
  0xfe, 0x00, 0x00, 0x00
};

const unsigned char PROGMEM icon_music_10[] = {
  0x38, 0x00, 0x04, 0x00, 0x04, 0x00, 0x04, 0x00, 
  0x0c, 0x00, 0x1f, 0x00, 0x1b, 0x00, 0x0e, 0x00, 
  0x04, 0x00, 0x00, 0x00
};

// ====================================================================
// MODULAR ENGINES INCLUDES
// ====================================================================
#include "sound_fx.h"
#include "internal_led.h"
#include "game_engine.h"
#include "sensors.h"
#include "led_engine.h"
#include "oled_engine.h"
#include "inputs.h"
#include "network_manager.h"
#include "web_server.h"

void applyHardwareOptimization() {
  // 1. Ultrasonic Sonar Dynamic ISR Attach / Detach
  if (hwPins.sonarEcho >= 0 && hwPins.sonarTrig >= 0) {
    if (!hwProfile.hasSonar) {
      detachInterrupt(digitalPinToInterrupt(hwPins.sonarEcho));
      pinMode(hwPins.sonarTrig, INPUT); // High-Z mode prevents current draw
      sonarDistanceCm = 999.0f;
    } else {
      pinMode(hwPins.sonarTrig, OUTPUT);
      digitalWrite(hwPins.sonarTrig, LOW);
      pinMode(hwPins.sonarEcho, INPUT);
      attachInterrupt(digitalPinToInterrupt(hwPins.sonarEcho), echoPinISR, CHANGE);
    }
  }

  // 2. SG90 Servo Actuator Dynamic PWM Attach / Detach
  if (hwPins.servoPin >= 0) {
    if (!hwProfile.hasServo) {
      ledcDetach(hwPins.servoPin);
      pinMode(hwPins.servoPin, INPUT);
    } else {
      ledcAttach(hwPins.servoPin, SERVO_FREQ, SERVO_RES_BITS);
      setServoAngle(servoAngle);
    }
  }

  // 3. Audio Speaker
  if (!hwProfile.hasSpeaker) {
    soundFxEnabled = false;
    if (hwPins.speakerPin >= 0) noTone(hwPins.speakerPin);
  }

  // 4. Desk LED Strip
  if (!hwProfile.hasLeds) {
    strip.clear();
    strip.show();
  }

  // Persist updated hardware profile to NVS
  Preferences hwPrefs;
  if (hwPrefs.begin("lumios_hw", false)) {
    hwPrefs.putBool("led", hwProfile.hasLeds);
    hwPrefs.putUShort("led_cnt", hwProfile.ledCount);
    hwPrefs.putBool("oled", hwProfile.hasOled);
    hwPrefs.putBool("sonar", hwProfile.hasSonar);
    hwPrefs.putBool("servo", hwProfile.hasServo);
    hwPrefs.putBool("snd", hwProfile.hasSpeaker);
    hwPrefs.putBool("audio", hwProfile.hasAudioOut);
    hwPrefs.putUChar("btns", hwProfile.numNavButtons);
    hwPrefs.putBool("touch", hwProfile.hasTouchButton);
    hwPrefs.putBool("ble_btn", hwProfile.hasBleButton);
    hwPrefs.end();
  }
  Serial.printf("[AUTO-OPT] Hardware profile applied: Sonar=%d, Servo=%d, LEDs=%d, Btns=%d\n",
                hwProfile.hasSonar, hwProfile.hasServo, hwProfile.hasLeds, hwProfile.numNavButtons);
}

// ====================================================================
// EARLY HARDWARE PROTECTION HOOK (Runs before static init)
// ====================================================================
__attribute__((constructor)) static void early_power_protection(void) {
  esp_brownout_disable();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
}

// ====================================================================
// SETUP
// ====================================================================
void setup() {
  esp_brownout_disable();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Disable hardware brownout reset loop

  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);
#endif
  delay(100);

  // Load custom dynamic GPIO pinout from NVS before peripheral init
  loadPinConfig();

  // Load user settings from NVS flash
  prefs.begin("lumios", false);
  ledColorOrder = prefs.getString("order", "GRB");
  calibG = prefs.getUChar("calib_g", 195);
  calibR = prefs.getUChar("calib_r", 255);
  calibB = prefs.getUChar("calib_b", 250);
  clockFace = prefs.getUChar("face", 0);
  brightness = prefs.getUChar("bri", 45);
  redVal = prefs.getUChar("r", 255);
  greenVal = prefs.getUChar("g", 214);
  blueVal = prefs.getUChar("b", 170);
  soundFxEnabled = prefs.getBool("snd", true);
  serviceLeds = prefs.getBool("srv_led", true);
  serviceBle = prefs.getBool("srv_ble", true);
  serviceSensors = prefs.getBool("srv_sns", true);
  serviceServo = prefs.getBool("srv_srv", true);
  bleMode = prefs.getUChar("mode", BLE_MODE_MEDIA);
  oledContrast = prefs.getUChar("contrast", 255);
  oledInverted = prefs.getBool("inv", false);
  airFaderMode = prefs.getUChar("air_fader", 0);
  presenceWakeEnabled = prefs.getBool("pres_wake", true);
  presenceDistanceCm = prefs.getUShort("pres_dist", 65);
  serviceRgbInternal = prefs.getBool("srv_rgb", true);
  rgbInternalMode = prefs.getUChar("rgb_mode", 0);
  rgbInternalBrightness = prefs.getUChar("rgb_bri", 80);
  rgbCustomR = prefs.getUChar("rgb_r", 0);
  rgbCustomG = prefs.getUChar("rgb_g", 240);
  rgbCustomB = prefs.getUChar("rgb_b", 255);
  rgbCustomColorIdx = prefs.getUChar("rgb_cidx", 0);
  lastPresenceTime = millis();

  // Load hardware profile & connected device choices
  Preferences hwPrefs;
  if (hwPrefs.begin("lumios_hw", true)) {
    hwProfile.hasLeds = hwPrefs.getBool("led", true);
    hwProfile.ledCount = hwPrefs.getUShort("led_cnt", NUM_LEDS);
    hwProfile.hasOled = hwPrefs.getBool("oled", false);
    hwProfile.hasSonar = hwPrefs.getBool("sonar", false);
    hwProfile.hasServo = hwPrefs.getBool("servo", false);
    hwProfile.hasSpeaker = hwPrefs.getBool("snd", false);
    hwProfile.hasAudioOut = hwPrefs.getBool("audio", false);
    hwProfile.numNavButtons = hwPrefs.getUChar("btns", 0);
    hwProfile.hasTouchButton = hwPrefs.getBool("touch", true);
    hwProfile.hasBleButton = hwPrefs.getBool("ble_btn", false);
    hwPrefs.end();
  }

  setupButtons();
  soundInit();
  delay(50);

  setupLEDs();
  delay(50);

  setupOLED();
  delay(50);

  setupSensors();
  applyHardwareOptimization();
  setupInternalRgb();
  setupGames();
  delay(50);

  bleKeyboard.begin();
  delay(50);

  soundPlayJingle(); // Audio feedback startup chime

  setupNetwork();
  setupWebServer();

  Serial.println(">>> System Ready! Modular Architecture Active. <<<");
}

// ====================================================================
// MAIN RUNTIME LOOP
// ====================================================================
static unsigned long lastTick = 0;
static unsigned long lastStreamShow = 0;

void loop() {
  handleWebServerLoop();

  // 60 FPS live frame rendering for Ambilight / Screen Capture
  if (streamDirty && (millis() - lastStreamShow >= 16)) {
    strip.show();
    lastStreamShow = millis();
    streamDirty = false;
  }

  soundUpdate();
  handleButtons();
  handleSerialMedia();
  updateSensorsLoop();
  updateInternalRgb();
  updateGamesLoop();
  updateLEDs();
  updateOLED();
  checkNvsSaveTimer();

  // 1-Second Maintenance Tick
  if (millis() - lastTick >= 1000) {
    lastTick = millis();
    if (mediaPlaying && mediaDur > 0 && mediaPos < mediaDur) {
      mediaPos++;
    }

    // Sunrise alarm NTP evaluation
    if (sunriseEnabled && !sunriseTriggered) {
      struct tm t;
      if (getLocalTime(&t, 0)) {
        if (t.tm_hour == sunriseHour && t.tm_min == sunriseMinute && t.tm_sec < 3) {
          sunriseTriggered = true;
          sunriseStartMs = millis();
          powerOn = true;
          Serial.printf("[ALARM] Sunrise triggered at %02d:%02d!\n", sunriseHour, sunriseMinute);
        }
      }
    }
  }

  handleNetworkLoop();
}
