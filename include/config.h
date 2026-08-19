#pragma once
#include <Arduino.h>

// ── Firmware version ────────────────────────────────────────────────────────
#define NANODECK_NAME    "NanoDeck"
#define NANODECK_VER     "1.0.0"

// ── Pin Definitions ─────────────────────────────────────────────────────────
// TFT ST7735 (SPI)
#define PIN_TFT_MOSI   13
#define PIN_TFT_CLK    14
#define PIN_TFT_CS     15
#define PIN_TFT_DC     16
#define PIN_TFT_RST    17
#define PIN_TFT_BL     32    // Optional Backlight PWM (or -1 if tied to 3.3V)

// OLED SSD1306 (I2C)
#define PIN_I2C_SDA    21
#define PIN_I2C_SCL    22
#define OLED_ADDRESS   0x3C
#define OLED_WIDTH     128
#define OLED_HEIGHT    64

// BMP280 (I2C)
#define BMP_ADDRESS    0x76   // or 0x77 — auto-probed

// DHT11
#define PIN_DHT        4
#define DHT_TYPE       DHT11

// Mechanical switches
#define PIN_SW_LEFT    25    // Nav / Previous
#define PIN_SW_RIGHT   26    // Action / App Drawer

// ── Display size ─────────────────────────────────────────────────────────────
#define TFT_W  128
#define TFT_H  160

// ── FreeRTOS ─────────────────────────────────────────────────────────────────
#define CORE_NET          0
#define CORE_DISPLAY      1
#define TASK_PRIO_NET     5
#define TASK_PRIO_SENSOR  4
#define TASK_PRIO_DISPLAY 6
#define TASK_PRIO_INPUT   7

// ── Timing ───────────────────────────────────────────────────────────────────
#define SENSOR_READ_INTERVAL_MS   10000UL   // 10 s
#define WEATHER_LOG_INTERVAL_MS   600000UL  // 10 min
#define NET_FETCH_INTERVAL_MS     10000UL   // 10 s
#define DISPLAY_REFRESH_MS        16UL      // 60 FPS frame timing

// ── Debounce / gesture timing ────────────────────────────────────────────────
#define DEBOUNCE_MS       35
#define SHORT_HOLD_MS    450
#define LONG_PRESS_MS    750
#define BOTH_PRESS_MS     80   // window for simultaneous press

// ── Storage paths ────────────────────────────────────────────────────────────
#define CFG_FILE       "/config.json"
#define WLOG_FILE      "/wlog.bin"
#define QUOTES_FILE    "/quotes.json"

// ── Weather log ──────────────────────────────────────────────────────────────
#define WLOG_MAX_SAMPLES  288   // 48 h @ 10-min interval

// ── Themes ───────────────────────────────────────────────────────────────────
enum ThemeId : uint8_t {
    THEME_CYBERPUNK = 0,
    THEME_NORD      = 1,
    THEME_GRUVBOX   = 2,
    THEME_DRACULA   = 3,
    THEME_MONOKAI   = 4,
    THEME_SOLARIZED = 5,
    THEME_MATRIX    = 6,
    THEME_AMBER_CRT = 7,
    THEME_COUNT     = 8
};

// RGB565 macro
#define RGB565(r,g,b) ((uint16_t)(((r)&0xF8)<<8)|(((g)&0xFC)<<3)|((b)>>3))

struct ThemePalette {
    const char* name;
    uint16_t bg;        // background
    uint16_t primary;   // main accent
    uint16_t secondary; // secondary accent
    uint16_t accent;    // highlight / warning
    uint16_t text;      // main text
    uint16_t dim;       // dimmed / subtitle text
    uint16_t surface;   // card / panel surface
};

extern const ThemePalette THEMES[THEME_COUNT];

// ── Shared data structures ───────────────────────────────────────────────────
struct SensorData {
    float temperature   = 0.0f;
    float humidity      = 0.0f;
    float pressure      = 0.0f;
    float altitude      = 0.0f;
    uint8_t zambretti   = 0;     // 1-26 Zambretti index
    int8_t  trend       = 0;     // -1 falling, 0 steady, +1 rising
    uint32_t updatedAt  = 0;
    bool valid          = false;
};

struct SystemStats {
    float cpuPercent    = 0.0f;
    float ramPercent    = 0.0f;
    float diskPercent   = 0.0f;
    float netRxKbps     = 0.0f;
    float netTxKbps     = 0.0f;
    uint32_t updatedAt  = 0;
    bool available      = false;
};

struct DockerContainer {
    char  name[32];
    char  status[16];   // "running", "exited", "restarting"
    bool  healthy       = false;
};

struct MediaInfo {
    char    title[64]   = "—";
    char    artist[48]  = "";
    bool    playing     = false;
    uint32_t position   = 0;
    uint32_t duration   = 0;
    uint32_t updatedAt  = 0;
    bool    available   = false;
};

struct NetStats {
    int32_t pingLocal   = -1;   // ms, -1 = timeout
    int32_t pingNet     = -1;
    int32_t rssi        = 0;
    uint32_t updatedAt  = 0;
};

struct MacroSlot {
    char name[24]       = "";
    char icon[8]        = "?";
    char endpoint[96]   = "";   // HTTP POST URL
    bool active         = false;
};

struct AlarmCfg {
    uint8_t hour        = 7;
    uint8_t minute      = 0;
    bool    enabled     = false;
    bool    snoozing    = false;
    uint32_t snoozeUntil = 0;
};

enum IconStyle : uint8_t {
    ICON_STYLE_NEON    = 0,  // Cyberpunk Neon Glow Rings & Vectors
    ICON_STYLE_PIXEL   = 1,  // 8-Bit Retro Arcade Matrix
    ICON_STYLE_MINIMAL = 2,  // Bauhaus Modern Flat Silhouettes
    ICON_STYLE_HUD     = 3,  // Sci-Fi Hologram Reticle & Target HUD
    ICON_STYLE_COUNT   = 4
};

enum OledMode : uint8_t {
    OLED_MODE_STATUS   = 0,  // Contextual App Status & Hints (Default)
    OLED_MODE_CLOCK    = 1,  // Live Digital Clock & Weather Widget
    OLED_MODE_SYS      = 2,  // Live CPU%, RAM%, Disk% & Network
    OLED_MODE_MEDIA    = 3,  // Animated Audio VU Needles & Track
    OLED_MODE_GPIO     = 4,  // Live GPIO Pin Logic Monitor
    OLED_MODE_OFF      = 5,  // OLED Display Off (Stealth Mode)
    OLED_MODE_COUNT    = 6
};

struct AppConfig {
    // WiFi
    char ssid[32]       = "";
    char password[64]   = "";
    // Local server
    char serverIP[24]   = "192.168.1.12";
    uint16_t serverPort = 9090;
    bool serverEnabled  = true;
    // Device
    ThemeId theme       = THEME_CYBERPUNK;
    uint8_t brightness  = 200;  // 0-255
    IconStyle iconStyle = ICON_STYLE_NEON;
    OledMode oledMode   = OLED_MODE_STATUS;
    bool tempUnitF      = false; // false=Celsius, true=Fahrenheit
    uint16_t autoDimSec = 120;   // 0=OFF, 60=1m, 120=2m, 300=5m
    bool clock12h       = false; // false=24h, true=12h
    uint8_t pomPreset   = 0;     // 0=25/5, 1=50/10, 2=15/3
    // Tasks
    char tasks[10][64];
    bool taskDone[10];
    uint8_t taskCount   = 0;
    // Macros
    MacroSlot macros[6];
    // Alarm
    AlarmCfg  alarm;
    // Pomodoro
    uint16_t pomWorkMin  = 25;
    uint16_t pomBreakMin = 5;
    // NTP
    char ntpServer[48]   = "pool.ntp.org";
    int8_t tzOffsetH     = 5;
    uint8_t tzOffsetM    = 30;
    // App Drawer Visibility Mask (15 apps, bit 0..14, default 0x7FFF all visible)
    uint16_t appVisibleMask = 0x7FFF;
};

// ── Global state (owned by respective tasks, shared via mutex) ───────────────
extern SensorData   g_sensor;
extern SystemStats  g_sysstat;
extern MediaInfo    g_media;
extern NetStats     g_net;
extern DockerContainer g_docker[8];
extern uint8_t      g_dockerCount;
extern AppConfig    g_cfg;

// Mutexes
extern SemaphoreHandle_t g_sensorMtx;
extern SemaphoreHandle_t g_netMtx;
extern SemaphoreHandle_t g_cfgMtx;

// Inter-task queues
struct ButtonEvent {
    enum Type : uint8_t {
        LEFT_SINGLE, LEFT_HOLD, RIGHT_SINGLE, RIGHT_LONG, BOTH
    } type;
};
extern QueueHandle_t g_btnQueue;

// Current theme (set by quick-settings, read by all renderers)
extern volatile ThemeId g_activeTheme;
inline const ThemePalette& theme() {
    return THEMES[g_activeTheme];
}
