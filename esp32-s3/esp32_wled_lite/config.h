#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include <WebSocketsServer.h>
#include <BleKeyboard.h>
#include <Preferences.h>
#include <qrcode.h>
#include <math.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_private/brownout.h"
#include "chaos_html_gz.h"

#define RGB_BUILTIN_PIN 48

// ====================================================================
// DYNAMIC HARDWARE PIN ARCHITECTURE (ESP32-S3-DevKitC-1 N16R8)
// ====================================================================
struct PinConfig {
  int8_t ledPin;         // Default: 1  (WS2812B Data)
  int8_t sonarTrig;      // Default: 2  (HC-SR04 Trig)
  int8_t sonarEcho;      // Default: 3  (HC-SR04 Echo)
  int8_t btnLeft;        // Default: 4  (Nav Left)
  int8_t btnRight;       // Default: 5  (Nav Right)
  int8_t btnSelect;      // Default: 7  (Nav Select)
  int8_t btnBle;         // Default: 9  (BLE Switcher)
  int8_t touchPin;       // Default: 13 (TTP223 Touch)
  int8_t servoPin;       // Default: 12 (SG90 Servo PWM)
  int8_t speakerPin;     // Default: 14 (Piezo Speaker Tone)
  int8_t oledSda;        // Default: 8  (I2C SDA)
  int8_t oledScl;        // Default: 6  (I2C SCL)
  int8_t internalRgbPin; // Default: 48 (Onboard WS2812 on DevKitC-1)
};

const PinConfig DEFAULT_PINS = {
  .ledPin         = 1,
  .sonarTrig      = 2,
  .sonarEcho      = 3,
  .btnLeft        = 4,
  .btnRight       = 5,
  .btnSelect      = 7,
  .btnBle         = 9,
  .touchPin       = 13,
  .servoPin       = 12,
  .speakerPin     = 14,
  .oledSda        = 8,
  .oledScl        = 6,
  .internalRgbPin = RGB_BUILTIN_PIN
};

extern PinConfig hwPins;
void loadPinConfig();
void savePinConfig();
void resetPinConfig();

#define NUM_LEDS        59    // Length of desk LED strip (59 LEDs)
#define BTN_BOOT        0     // Onboard ESP32-S3 BOOT Button (GPIO 0, Hardware Strapping)

// Legacy compatibility aliases pointing to dynamic hwPins
#define I2C_SDA         hwPins.oledSda
#define I2C_SCL         hwPins.oledScl
#define LED_PIN         hwPins.ledPin
#define BTN_NAV_LEFT    hwPins.btnLeft
#define BTN_NAV_SELECT  hwPins.btnSelect
#define BTN_NAV_RIGHT   hwPins.btnRight
#define BTN_BLE_MODE    hwPins.btnBle
#define TOUCH_PIN       hwPins.touchPin
#define SPEAKER_PIN     hwPins.speakerPin
#define HC_TRIG_PIN     hwPins.sonarTrig
#define HC_ECHO_PIN     hwPins.sonarEcho
#define SERVO_PIN       hwPins.servoPin

// Power & Protection
#define MAX_POWER_MILLIAMPS 1000 // 1.0A clamp to prevent USB 5V rail brownouts
#define SUNRISE_DURATION_MS (20UL * 60UL * 1000UL) // 20-minute sunrise alarm ramp

#include "sound_fx.h"

// ====================================================================
// DATA STRUCTURES & ENUMERATIONS
// ====================================================================
enum OSState {
  OS_STATE_CAROUSEL = 0,  // Horizontal Carousel App Launcher
  OS_STATE_APP = 1        // Inside active App
};

enum AppID {
  APP_MUSIC = 0,          // Now Playing HUD (Album Art, Song, Sine visualizer)
  APP_LIGHTS = 1,         // Desk Ambient Lights (Effects, Brightness, Colors)
  APP_BLUETOOTH = 2,      // BLE Dial / Wireless Mouse / Keyboard
  APP_CLOCK = 3,          // Retro Digital Clock + Watch Faces
  APP_SENSORS = 4,        // Distance, Plant Moisture, Temp
  APP_SETTINGS = 5,       // System Services & Toggles
  APP_GAMES = 6           // Retro Arcade Mini Games (Snake, Pong, Invaders, Flappy)
};
#define NUM_APPS 7

enum BLEMode {
  BLE_MODE_MEDIA = 0,     // Media Dial (Play/Pause, Vol, Track)
  BLE_MODE_MOUSE = 1,     // Wireless Mouse (Click, Scroll)
  BLE_MODE_KEYBOARD = 2   // Keyboard Shortcuts / Macros
};
#define NUM_BLE_MODES 3

enum ServoMode {
  SERVO_MODE_VOLUME = 0,      // Physical Media Volume / Progress Gauge
  SERVO_MODE_RADAR_SWEEP = 1, // Autonomous Sonar Radar Sweeper (15° <-> 165°)
  SERVO_MODE_PROXIMITY = 2,   // Interactive Proximity Follower / Target Tracker
  SERVO_MODE_MANUAL = 3       // Manual Angle Calibration (0 - 180 deg)
};
#define NUM_SERVO_MODES 4

// ====================================================================
// IOT HARDWARE ATTACHMENT PROFILE & SELF-OPTIMIZATION MANIFEST
// ====================================================================
struct HardwareProfile {
  bool hasLeds;          // WS2812B desk strip (GPIO 1)
  uint16_t ledCount;     // Default 59 LEDs
  bool hasOled;          // SH1106 / SSD1306 (GPIO 8/6)
  bool hasSonar;         // HC-SR04 ultrasonic (GPIO 2/3)
  bool hasServo;         // SG90 Micro servo motor (GPIO 12)
  bool hasSpeaker;       // Tone audio speaker (GPIO 14)
  bool hasAudioOut;      // Type-C / 3.5mm jack DAC audio bridge
  uint8_t numNavButtons; // 0 = Web only, 1 = Single Multi-function, 3 = Left/Select/Right
  bool hasTouchButton;   // TTP223 capacitive touch button (GPIO 13)
  bool hasBleButton;     // Dedicated physical BLE switcher (GPIO 9)
};

enum SettingsCategory {
  SET_CAT_MAIN = 0,    // Categories folder list
  SET_CAT_HARDWARE,    // Attached devices & switches configurator
  SET_CAT_SERVICES,    // Active runtime subsystem engines
  SET_CAT_DISPLAY,     // Contrast, Invert, Flip
  SET_CAT_RADAR,       // Sonar Radar presence, Air-Fader, Anti-Green filter
  SET_CAT_RGB,         // Onboard Internal RGB LED (Mode, Bri, Color)
  SET_CAT_SYSTEM       // Diagnostics, Wi-Fi, Reboot
};
#define NUM_SET_CATEGORIES 6

struct ClockTimeData {
  int hour;
  int minute;
  int second;
  int day;
  int month;
  int year;
  int wday;
  bool isNtp;
  char timeStr[16];     // "16:20"
  char secStr[8];       // "45"
  char dateStr[24];     // "SAT, 07 NOV"
  char dayStr[8];       // "SAT"
  char fullDateStr[24]; // "07.11.2026"
};

enum OLEDMode {
  OLED_MODE_MUSIC = 0,    // Dedicated Music HUD (Album Art + Song + Progress + Visualizer)
  OLED_MODE_CLOCK = 1,    // Retro Digital Clock + 7 Watch Faces + Telemetry
  OLED_MODE_SPECTRUM = 2, // Full 128px High-Density Audio Spectrum Visualizer
  OLED_MODE_AMBIENT = 3,  // Ambient LED Strip Real-Time Mirror
  OLED_MODE_BANNER = 4,   // Custom User Message Marquee Banner
  OLED_MODE_QR_WEB = 5,   // QR Code to open Web Studio URL on phone
  OLED_MODE_QR_WIFI = 6,  // QR Code to instant-connect smartphone to Wi-Fi
  OLED_MODE_LYRICS = 7,   // Live Karaoke Synced Lyrics with Smooth Word Wipe
  OLED_MODE_VIDEO  = 8    // Real-Time 128x64 Monochrome Video & GIF Player
};

// ====================================================================
// SHARED GLOBAL PERIPHERAL INSTANCES
// ====================================================================
extern Adafruit_NeoPixel strip;
extern WebServer server;
extern WebSocketsServer webSocket;
extern BleKeyboard bleKeyboard;
extern U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2;
extern Preferences prefs;

// ====================================================================
// SHARED SYSTEM STATE VARIABLES
// ====================================================================
// Streaming
extern bool isLiveStreaming;
extern unsigned long lastStreamPacketTime;
extern volatile bool streamDirty;

// Lighting Engine State
extern bool powerOn;
extern uint8_t brightness;
extern uint8_t currentEffect;
extern uint8_t effectSpeed;
extern uint8_t redVal;
extern uint8_t greenVal;
extern uint8_t blueVal;
extern uint8_t appliedBrightness;

// Color Calibration & Hardware Color Order
extern String ledColorOrder;
extern neoPixelType currentNeoType;
extern uint8_t calibR;
extern uint8_t calibG;
extern uint8_t calibB;

// Sunrise Alarm
extern bool sunriseEnabled;
extern int sunriseHour;
extern int sunriseMinute;
extern bool sunriseTriggered;
extern unsigned long sunriseStartMs;

// Audio & WebAudio
extern float browserAudioLevel;
extern unsigned long lastBrowserAudio;
#define BROWSER_AUDIO_TIMEOUT 1200

#define NUM_EFFECTS 10
extern const char* effectNames[NUM_EFFECTS];

// Media Metadata & Telemetry
extern String mediaApp;
extern String mediaTitle;
extern String mediaArtist;
extern int mediaPos;
extern int mediaDur;
extern bool mediaPlaying;
extern unsigned long lastMediaUpdate;
extern int scrollOffset;
extern unsigned long lastScrollTime;

// OLED Display Configuration
extern int oledMode;
extern int clockFace;
extern int oledArtPos;
extern int oledVisStyle;
extern bool oledShowIcon;
extern bool oledShowProgress;
extern bool oledShowDivider;
extern bool oledInverted;
extern bool oledFlipped;
extern bool oledEnabled;
extern bool oledFound;
extern bool oledAutoSwitch;
extern uint8_t oledContrast;
extern String oledCustomText;
extern int bannerScrollOffset;
extern unsigned long lastBannerScroll;
extern unsigned long lastOledUpdate;
extern unsigned long lastI2cDone;

// Album Art
extern uint8_t currentAlbumArt[512];
extern int currentArtWidth;
extern int currentArtHeight;
extern bool hasAlbumArt;

// Live Synced Lyrics HUD
extern String lyricsLinePrev;
extern String lyricsLineCurr;
extern String lyricsLineNext;
extern float lyricsWipeProgress;
extern int lyricsTrackPosSec;
extern int lyricsTrackDurSec;

// 128x64 Video & GIF Player Frame (1024 bytes)
extern uint8_t oledVideoBuffer[1024];
extern bool oledVideoNewFrame;

// OSD Toasts
extern String osdMsg;
extern unsigned long osdUntil;

// OS & Carousel Navigation State
extern int osState;
extern int carouselIndex;
extern int bleMode;
extern int settingsSelectIdx;
extern int settingsCategory;
extern int settingsSubIdx;
extern float carouselSlideOffset;
extern HardwareProfile hwProfile;
void applyHardwareOptimization();

// Modular Service Manager
extern bool serviceLeds;
extern bool serviceBle;
extern bool serviceSensors;
extern bool serviceServo;
extern bool soundFxEnabled;
extern bool serviceWeb;
extern bool serviceRgbInternal;
extern uint8_t rgbInternalMode;       // 0: Smart Status, 1: Mirror Strip, 2: Audio VU, 3: Game FX, 4: Solid Color, 5: Rainbow, 6: Breathe, 7: OFF
extern uint8_t rgbInternalBrightness; // 0..255 (default 80)
extern uint8_t rgbInternalR;
extern uint8_t rgbInternalG;
extern uint8_t rgbInternalB;
extern uint8_t rgbCustomR;
extern uint8_t rgbCustomG;
extern uint8_t rgbCustomB;
extern uint8_t rgbCustomColorIdx;
void setupInternalRgb();
void updateInternalRgb();
void triggerRgbFlash(uint8_t r, uint8_t g, uint8_t b, unsigned long durationMs = 200);

// Mini Games Arcade State
extern uint8_t activeGameId;          // 0: Snake, 1: Pong/Bricks, 2: Space Invaders, 3: Flappy Pixel
extern uint8_t gameState;             // 0: Menu, 1: Playing, 2: Game Over
extern uint16_t gameScore;
extern uint16_t gameHighScore[4];
void setupGames();
void updateGamesLoop();
void handleGameInput(int btnCode, bool isHold = false);

// Sensors & Actuators Telemetry State
extern float sonarDistanceCm;
extern int servoAngle;
extern int servoMode;
extern bool gestureControlEnabled;
extern uint8_t airFaderMode;        // 0 = OFF, 1 = LED Brightness, 2 = Media Volume
extern bool presenceWakeEnabled;    // Auto-wake OLED & LEDs on desk approach
extern uint16_t presenceDistanceCm; // Presence detection threshold in cm (default 65cm)
extern bool deskPresenceDetected;   // True when target within presence threshold
extern unsigned long lastPresenceTime;
extern bool displayDimmed;

// Network & Multi-AP
extern bool mdnsStarted;
extern const char* const wifi_ssids[];
extern const char* const wifi_passwords[];
extern const int numWifiNets;
extern int currentWifiNet;
extern bool staConnecting;
extern unsigned long lastStaProbe;
extern unsigned long staProbeStart;

// ====================================================================
// BITMAP ASSETS
// ====================================================================
extern const unsigned char default_album_art_64[] PROGMEM;
extern const unsigned char icon_spotify_10[] PROGMEM;
extern const unsigned char icon_youtube_10[] PROGMEM;
extern const unsigned char icon_music_10[] PROGMEM;

// ====================================================================
// FORWARD DECLARATIONS OF CROSS-MODULE FUNCTIONS
// ====================================================================
void triggerOSD(String msg, unsigned long ms = 1200);
void sendBleMediaKey(const MediaKeyReport& key);
void sendBleKeyboardKey(uint8_t key, uint8_t modifiers = 0);
void setLedColorOrder(String ord, bool saveToPrefs = true);
uint8_t calculateSafeBrightness(uint8_t targetBri, uint8_t r, uint8_t g, uint8_t b);
void applyCurrentLighting(bool forceShow = true);
ClockTimeData getClockTime();
String getUptimeString();
String formatTime(int sec);
void setServoAngle(int deg);
void setupSensors();
void updateSensorsLoop();
void setupServo();
void updateServo(unsigned long now);
void soundUpdate();
void registerPresence(unsigned long now);
void checkNvsSaveTimer();
void markSettingsDirty();
