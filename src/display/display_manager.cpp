#include "display_manager.h"
#include <Wire.h>
#include <WiFi.h>
#include <time.h>
#include "../sensors/sensor_manager.h"
#include "../storage/storage_manager.h"
#include "../apps/apps_productivity.h"

// ── Theme Palettes (RGB565) ──────────────────────────────────────────────────
const ThemePalette THEMES[THEME_COUNT] = {
    {   // THEME_CYBERPUNK
        "Cyberpunk",
        RGB565(10,  10,  20),   // bg: deep dark blue
        RGB565(255, 0,   255),  // primary: neon magenta
        RGB565(0,   255, 255),  // secondary: neon cyan
        RGB565(255, 224, 0),    // accent: bright yellow
        RGB565(255, 255, 255),  // text: crisp white
        RGB565(120, 120, 160),  // dim: muted purple-gray
        RGB565(20,  20,  46),   // surface: dark neon card
    },
    {   // THEME_NORD
        "Nord Frost",
        RGB565(46,  52,  64),   // bg: Polar Night #2E3440
        RGB565(136, 192, 208),  // primary: Frost Cyan #88C0D0
        RGB565(129, 161, 193),  // secondary: Frost Blue #81A1C1
        RGB565(235, 203, 139),  // accent: Aurora Yellow #EBCB8B
        RGB565(236, 239, 244),  // text: Snow White #ECEFF4
        RGB565(94,  110, 130),  // dim: Slate Polar #5E6E82
        RGB565(59,  66,  82),   // surface: Polar Surface #3B4252
    },
    {   // THEME_GRUVBOX
        "Gruvbox",
        RGB565(40,  40,  40),   // bg: Dark Hard Stone #282828
        RGB565(254, 128, 25),   // primary: Gruvbox Orange #FE8019
        RGB565(142, 192, 124),  // secondary: Gruvbox Aqua #8EC07C
        RGB565(250, 189, 47),   // accent: Gruvbox Yellow #FABD2F
        RGB565(235, 219, 178),  // text: Warm Cream #EBDBB2
        RGB565(146, 131, 116),  // dim: Stone Gray #928374
        RGB565(60,  56,  54),   // surface: Dark Surface #3C3836
    },
    {   // THEME_DRACULA
        "Dracula",
        RGB565(40,  42,  54),   // bg: Midnight Vampire #282A36
        RGB565(255, 121, 198),  // primary: Dracula Pink #FF79C6
        RGB565(139, 233, 253),  // secondary: Cyan Blade #8BE9FD
        RGB565(189, 147, 249),  // accent: Purple Velvet #BD93F9
        RGB565(248, 248, 242),  // text: Light Cream #F8F8F2
        RGB565(98,  114, 164),  // dim: Slate Comment #6272A4
        RGB565(68,  71,  90),   // surface: Dark Line Card #44475A
    },
    {   // THEME_MONOKAI
        "Monokai Pro",
        RGB565(45,  42,  46),   // bg: Charcoal Dark #2D2A2E
        RGB565(255, 216, 102),  // primary: Bright Yellow #FFD866
        RGB565(169, 220, 118),  // secondary: Mint Green #A9DC76
        RGB565(255, 97,  136),  // accent: Red Rose #FF6188
        RGB565(252, 252, 250),  // text: Crisp White #FCFCFA
        RGB565(114, 112, 114),  // dim: Dim Gray #727072
        RGB565(64,  62,  65),   // surface: Pro Card #403E41
    },
    {   // THEME_SOLARIZED
        "Solarized",
        RGB565(0,   43,  54),   // bg: Base03 Deep Teal #002B36
        RGB565(42,  161, 152),  // primary: Solar Cyan #2AA198
        RGB565(38,  139, 210),  // secondary: Solar Blue #268BD2
        RGB565(181, 137, 0),    // accent: Solar Yellow #B58900
        RGB565(147, 161, 161),  // text: Base1 Text #93A1A1
        RGB565(88,  110, 117),  // dim: Base01 Dim #586E75
        RGB565(7,   54,  66),   // surface: Base02 Surface #073642
    },
    {   // THEME_MATRIX
        "Matrix Green",
        RGB565(0,   0,   0),    // bg: True Deep Black
        RGB565(0,   255, 65),   // primary: Electric Phosphor Green
        RGB565(0,   180, 50),   // secondary: Forest Emerald Green
        RGB565(127, 255, 0),    // accent: Chartreuse Glow
        RGB565(200, 255, 200),  // text: High-vis Glow Green
        RGB565(0,   90,  20),   // dim: Dark Phosphor
        RGB565(3,   24,  6),    // surface: Matrix Dark Panel
    },
    {   // THEME_AMBER_CRT
        "Amber PipBoy",
        RGB565(0,   0,   0),    // bg: True CRT Black
        RGB565(255, 176, 0),    // primary: Amber Phosphor #FFB000
        RGB565(255, 120, 0),    // secondary: Warm Orange Glow
        RGB565(255, 220, 0),    // accent: Bright Yellow Phosphor
        RGB565(255, 230, 140),  // text: Soft Amber Glow
        RGB565(130, 80,  0),    // dim: Dark Amber
        RGB565(30,  18,  0),    // surface: Faint Scanline Card
    }
};

static TFT_eSPI        _tft;
static TFT_eSprite     _spr(&_tft);
static Adafruit_SSD1306 _oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

static bool     _oledNeedsRedraw = true;
static uint32_t _lastOledSec     = 0;
static uint32_t _lastOledSensor  = 0;

// Toast state
static char     _toastMsg[40]    = "";
static uint32_t _toastExpires    = 0;

// Home widget state
static uint8_t  _homeWidgetIdx   = 0; // 0=Clock, 1=Weather, 2=Stats

// Drawer state
static int8_t   _drawerSel       = 0;
static int8_t   _drawerScrollY   = 0;

// Quick settings state
static int8_t   _qsSel           = 0;

// About & Manual state
static uint8_t  _aboutPage       = 0; // 0=Info, 1=Controls, 2=Apps, 3=Sensors
static const uint8_t ABOUT_TOTAL_PAGES = 4;

namespace DisplayManager {

void begin() {
    // 1. Initialize TFT and offscreen double-buffer Sprite
    _tft.init();
    _tft.setRotation(2); // 180 deg
    _spr.setColorDepth(16);
    _spr.createSprite(TFT_W, TFT_H);
    _spr.fillSprite(theme().bg);

    // 2. Initialize Backlight PWM if configured
    #if defined(PIN_TFT_BL) && (PIN_TFT_BL >= 0)
    ledcSetup(0, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, 0);
    setBrightness(g_cfg.brightness);
    #endif

    // 3. Initialize Fast 400kHz OLED
    if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (_oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
            _oled.clearDisplay();
            _oled.setTextColor(SSD1306_WHITE);
            _oled.display();
        }
        xSemaphoreGive(g_i2cMtx);
    }
}

static uint32_t _lastActivityMs = 0;
static bool     _isDimmed = false;

void handleActivity() {
    _lastActivityMs = millis();
    if (_isDimmed) {
        _isDimmed = false;
        setBrightness(g_cfg.brightness);
    }
}

void setBrightness(uint8_t val) {
    #if defined(PIN_TFT_BL) && (PIN_TFT_BL >= 0)
    ledcWrite(0, val);
    #endif
}

TFT_eSprite& sprite() { return _spr; }
Adafruit_SSD1306& oled() { return _oled; }
void requestOledUpdate() { _oledNeedsRedraw = true; }

void showToast(const char* msg, uint32_t durMs) {
    handleActivity();
    strlcpy(_toastMsg, msg, sizeof(_toastMsg));
    _toastExpires = millis() + durMs;
    _oledNeedsRedraw = true;
}

void showBoot() {
    const ThemePalette& T = THEMES[THEME_CYBERPUNK];

    // OLED simple boot
    if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        _oled.clearDisplay();
        _oled.setCursor(0, 16);
        _oled.setTextSize(2);
        _oled.print("NanoDeck");
        _oled.display();
        xSemaphoreGive(g_i2cMtx);
    }

    const char* lines[] = {
        "> INIT CORE_0...",
        "> INIT CORE_1...",
        "> MOUNT SPIFFS...",
        "> VFS READY.",
        "> SYS_TICK: 100HZ",
        "> WIFI_MODE: STA",
        "> MEM_CHECK: OK"
    };
    
    // 1. Terminal-like print
    for (int i = 0; i < 7; i++) {
        _spr.fillSprite(T.bg);
        
        // Draw logo at top
        _spr.setTextSize(2);
        _spr.setTextColor(T.primary);
        _spr.drawString("NANO", 16, 20);
        _spr.setTextColor(T.secondary);
        _spr.drawString("DECK", 64, 20);
        
        _spr.setTextSize(1);
        _spr.setTextColor(T.dim);
        
        // Draw previous lines
        for (int j = 0; j <= i; j++) {
            _spr.drawString(lines[j], 10, 56 + (j * 10));
        }
        
        _spr.pushSprite(0, 0);
        delay(60 + (rand() % 60)); // Random terminal delay
    }
    
    // 2. Glitch effect on Logo
    for (int g = 0; g < 6; g++) {
        _spr.fillSprite(T.bg);
        
        int xOff = (rand() % 7) - 3; // -3 to +3
        int yOff = (rand() % 5) - 2; // -2 to +2
        
        _spr.setTextSize(2);
        _spr.setTextColor((g % 2 == 0) ? T.primary : T.accent);
        _spr.drawString("NANO", 16 + xOff, 20 + yOff);
        _spr.setTextColor((g % 2 == 0) ? T.secondary : RGB565(255,255,255));
        _spr.drawString("DECK", 64 - xOff, 20 - yOff);
        
        _spr.setTextSize(1);
        _spr.setTextColor(T.dim);
        for (int j = 0; j < 7; j++) {
            _spr.drawString(lines[j], 10, 56 + (j * 10));
        }
        
        // Glitch horizontal lines across logo
        _spr.drawFastHLine(0, 20 + (rand()%16), TFT_W, T.primary);
        _spr.drawFastHLine(0, 20 + (rand()%16), TFT_W, T.secondary);
        
        _spr.pushSprite(0, 0);
        delay(40);
    }
    
    // 3. Final clean frame with progress bar
    for (int p = 0; p <= 10; p++) {
        _spr.fillSprite(T.bg);
        
        _spr.setTextSize(2);
        _spr.setTextColor(T.primary);
        _spr.drawString("NANO", 16, 20);
        _spr.setTextColor(T.secondary);
        _spr.drawString("DECK", 64, 20);
        
        _spr.setTextSize(1);
        _spr.setTextColor(T.dim);
        for (int j = 0; j < 7; j++) {
            _spr.drawString(lines[j], 10, 56 + (j * 10));
        }
        
        drawProgressBar(14, 136, 100, 8, p / 10.0f, T.accent);
        
        _spr.pushSprite(0, 0);
        delay(25);
    }
    
    delay(200);
}

// ── Common Sprite Drawing Helpers ────────────────────────────────────────────
void drawHeader(const char* title) {
    const ThemePalette& T = theme();
    _spr.fillRect(0, 0, TFT_W, 18, T.surface);
    _spr.drawFastHLine(0, 18, TFT_W, T.primary);
    _spr.setTextColor(T.primary);
    _spr.setTextSize(1);
    _spr.drawString(title, 4, 4);
}

void drawCard(int16_t x, int16_t y, int16_t w, int16_t h, const char* label) {
    const ThemePalette& T = theme();
    _spr.fillRoundRect(x, y, w, h, 4, T.surface);
    _spr.drawRoundRect(x, y, w, h, 4, T.dim);
    if (label) {
        _spr.setTextColor(T.dim);
        _spr.setTextSize(1);
        _spr.drawString(label, x + 4, y + 4);
    }
}

void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float pct, uint16_t color) {
    const ThemePalette& T = theme();
    uint16_t c = color ? color : T.primary;
    _spr.fillRoundRect(x, y, w, h, 2, T.surface);
    _spr.drawRoundRect(x, y, w, h, 2, T.dim);
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    int16_t fill = (int16_t)(pct * (w - 2));
    if (fill > 0) _spr.fillRect(x + 1, y + 1, fill, h - 2, c);
}

void drawScrollingText(const char* text, int16_t x, int16_t y, int16_t maxW, uint16_t color, uint8_t size) {
    if (!text) return;
    _spr.setTextSize(size);
    _spr.setTextColor(color);
    int16_t charW = 6 * size;
    int16_t textW = (int16_t)strlen(text) * charW;

    if (textW <= maxW) {
        _spr.drawString(text, x, y);
    } else {
        int16_t overflow = textW - maxW + 20;
        int16_t offset = (millis() / 40) % (overflow * 2);
        if (offset > overflow) offset = overflow * 2 - offset;
        _spr.drawString(text, x - offset, y);
    }
}

// ── Built-in System UI Screens ───────────────────────────────────────────────
static void renderHomeScreen() {
    const ThemePalette& T = theme();
    drawHeader("NanoDeck");

    struct tm ti;
    bool hasTime = getLocalTime(&ti, 0);

    if (_homeWidgetIdx == 0) {
        if (hasTime) {
            char timeBuf[10];
            snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
            _spr.setTextSize(3);
            _spr.setTextColor(T.primary);
            _spr.drawString(timeBuf, (TFT_W - 5 * 18) / 2, 28);

            char secBuf[8];
            snprintf(secBuf, sizeof(secBuf), ":%02d", ti.tm_sec);
            _spr.setTextSize(1);
            _spr.setTextColor(T.secondary);
            _spr.drawString(secBuf, (TFT_W - 5 * 18) / 2 + 5 * 18 + 2, 42);

            char dateBuf[20];
            const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
            snprintf(dateBuf, sizeof(dateBuf), "%s %02d/%02d", days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1);
            _spr.setTextColor(T.dim);
            _spr.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 60);
        } else {
            _spr.setTextSize(2);
            _spr.setTextColor(T.dim);
            _spr.drawString("Syncing...", 12, 40);
        }

        drawCard(4, 76, TFT_W - 8, 36, "Sensor Summary");
        char sensBuf[32];
        snprintf(sensBuf, sizeof(sensBuf), "%.1f C  %.0f%%", g_sensor.temperature, g_sensor.humidity);
        _spr.setTextColor(T.text);
        _spr.setTextSize(1);
        _spr.drawString(sensBuf, 12, 94);

        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        _spr.fillRoundRect(4, 118, TFT_W - 8, 18, 3, T.surface);
        _spr.drawRoundRect(4, 118, TFT_W - 8, 18, 3, T.secondary);
        drawScrollingText(fc, 8, 123, TFT_W - 16, T.secondary, 1);

    } else if (_homeWidgetIdx == 1) {
        drawCard(4, 24, TFT_W - 8, 110, "Server Health");
        _spr.setTextColor(T.text);
        _spr.setTextSize(1);
        _spr.drawString("CPU", 10, 42);
        drawProgressBar(38, 42, TFT_W - 50, 7, g_sysstat.cpuPercent / 100.0f, T.primary);

        _spr.drawString("RAM", 10, 58);
        drawProgressBar(38, 58, TFT_W - 50, 7, g_sysstat.ramPercent / 100.0f, T.secondary);

        _spr.drawString("Disk", 10, 74);
        drawProgressBar(38, 74, TFT_W - 50, 7, g_sysstat.diskPercent / 100.0f, T.accent);

        char net[32];
        snprintf(net, sizeof(net), "Net: %.0f/%.0f kb/s", g_sysstat.netRxKbps, g_sysstat.netTxKbps);
        _spr.setTextColor(T.dim);
        _spr.drawString(net, 10, 94);

        char ip[32];
        snprintf(ip, sizeof(ip), "WiFi: %s", WiFi.localIP().toString().c_str());
        _spr.drawString(ip, 10, 110);
    }

    for (int i = 0; i < 2; i++) {
        uint16_t c = (i == _homeWidgetIdx) ? T.primary : T.dim;
        _spr.fillCircle(TFT_W / 2 - 6 + i * 12, TFT_H - 8, 2, c);
    }
}

// ── 4 Distinct App Icon Rendering Styles (Neon, Pixel, Minimal, HUD) ─────────
static void drawLogoNeon(TFT_eSprite& spr, int16_t cx, int16_t cy, uint8_t idx, uint16_t color, uint16_t accent, const ThemePalette& T) {
    switch (idx) {
        case 0: { // Clock (Neon Bezel, Ticks, Hands & Core)
            spr.drawCircle(cx, cy, 17, T.dim);
            spr.drawCircle(cx, cy, 16, color);
            spr.drawCircle(cx, cy, 15, accent);
            spr.drawFastVLine(cx, cy - 14, 3, color);
            spr.drawFastVLine(cx, cy + 11, 3, color);
            spr.drawFastHLine(cx - 14, cy, 3, color);
            spr.drawFastHLine(cx + 11, cy, 3, color);
            spr.drawLine(cx, cy, cx, cy - 9, color);
            spr.drawLine(cx + 1, cy, cx + 1, cy - 9, color);
            spr.drawLine(cx, cy, cx + 9, cy + 3, accent);
            spr.fillCircle(cx, cy, 2, accent);
            spr.drawPixel(cx, cy, TFT_WHITE);
            break;
        }
        case 1: { // Weather (Sun Rays + Neon Cloud)
            spr.drawCircle(cx + 6, cy - 6, 8, T.dim);
            spr.fillCircle(cx + 6, cy - 6, 7, accent);
            for (int i = 0; i < 8; i++) {
                float a = i * 45.0f * 0.0174533f;
                int16_t x1 = cx + 6 + (int16_t)(9 * cos(a));
                int16_t y1 = cy - 6 + (int16_t)(9 * sin(a));
                int16_t x2 = cx + 6 + (int16_t)(13 * cos(a));
                int16_t y2 = cy - 6 + (int16_t)(13 * sin(a));
                spr.drawLine(x1, y1, x2, y2, accent);
            }
            spr.fillCircle(cx - 6, cy + 4, 6, color);
            spr.fillCircle(cx + 1, cy + 2, 7, color);
            spr.fillCircle(cx + 7, cy + 5, 5, color);
            spr.fillRoundRect(cx - 12, cy + 5, 24, 8, 4, color);
            spr.drawRoundRect(cx - 13, cy + 4, 26, 10, 5, T.dim);
            break;
        }
        case 2: { // Graph (Axes, Dynamic Gradient Bars & Trendline)
            spr.drawFastVLine(cx - 14, cy - 14, 28, accent);
            spr.drawFastHLine(cx - 14, cy + 14, 28, accent);
            spr.fillRect(cx - 10, cy + 4, 5, 10, accent);
            spr.fillRect(cx - 3, cy - 2, 5, 16, color);
            spr.fillRect(cx + 4, cy - 10, 5, 24, accent);
            spr.drawLine(cx - 8, cy + 4, cx - 1, cy - 2, color);
            spr.drawLine(cx - 1, cy - 2, cx + 6, cy - 10, color);
            spr.fillCircle(cx - 8, cy + 4, 2, TFT_WHITE);
            spr.fillCircle(cx - 1, cy - 2, 2, TFT_WHITE);
            spr.fillCircle(cx + 6, cy - 10, 2, TFT_WHITE);
            break;
        }
        case 3: { // Network (Tower Beacon & Concentric Arcs)
            spr.fillTriangle(cx - 5, cy + 14, cx + 5, cy + 14, cx, cy + 4, accent);
            spr.fillCircle(cx, cy + 3, 2, color);
            spr.drawPixel(cx, cy + 3, TFT_WHITE);
            for (int r = 6; r <= 16; r += 5) {
                uint16_t c = (r == 11) ? accent : color;
                for (int deg = 45; deg <= 135; deg += 8) {
                    float rad = deg * 0.0174533f;
                    spr.drawPixel(cx - (int16_t)(r * cos(rad)), cy + 3 - (int16_t)(r * sin(rad)), c);
                }
            }
            break;
        }
        case 4: { // System (Microchip Die, Traces & Pins)
            spr.fillRoundRect(cx - 12, cy - 12, 24, 24, 3, T.surface);
            spr.drawRoundRect(cx - 13, cy - 13, 26, 26, 4, T.dim);
            spr.drawRoundRect(cx - 12, cy - 12, 24, 24, 3, color);
            spr.fillRoundRect(cx - 6, cy - 6, 12, 12, 2, accent);
            spr.drawPixel(cx, cy, TFT_WHITE);
            for (int p = -8; p <= 8; p += 4) {
                spr.drawFastHLine(cx - 16, cy + p, 4, color);
                spr.drawFastHLine(cx + 12, cy + p, 4, color);
                spr.drawFastVLine(cx + p, cy - 16, 4, color);
                spr.drawFastVLine(cx + p, cy + 12, 4, color);
            }
            break;
        }
        case 5: { // Settings (High-Tech Rotating Cogwheel & Core)
            spr.drawCircle(cx, cy, 17, T.dim);
            spr.fillCircle(cx, cy, 10, T.surface);
            spr.drawCircle(cx, cy, 10, color);
            spr.drawCircle(cx, cy, 14, accent);
            spr.fillCircle(cx, cy, 4, accent);
            spr.drawCircle(cx, cy, 4, color);
            spr.drawPixel(cx, cy, TFT_WHITE);
            for (int i = 0; i < 8; i++) {
                float a = i * 45.0f * 0.0174533f;
                int16_t x1 = cx + (int16_t)(10 * cos(a));
                int16_t y1 = cy + (int16_t)(10 * sin(a));
                int16_t x2 = cx + (int16_t)(15 * cos(a));
                int16_t y2 = cy + (int16_t)(15 * sin(a));
                spr.drawLine(x1, y1, x2, y2, color);
                spr.drawPixel(x2, y2, accent);
            }
            break;
        }
        case 6: { // Pomodoro (Dual Chamber Hourglass)
            spr.fillRoundRect(cx - 12, cy - 15, 24, 3, 1, color);
            spr.fillRoundRect(cx - 12, cy + 12, 24, 3, 1, color);
            spr.drawLine(cx - 10, cy - 12, cx, cy, color);
            spr.drawLine(cx + 10, cy - 12, cx, cy, color);
            spr.drawLine(cx - 10, cy + 12, cx, cy, color);
            spr.drawLine(cx + 10, cy + 12, cx, cy, color);
            spr.fillTriangle(cx - 7, cy - 11, cx + 7, cy - 11, cx, cy - 2, accent);
            spr.drawFastVLine(cx, cy, 5, accent);
            spr.fillTriangle(cx - 7, cy + 11, cx + 7, cy + 11, cx, cy + 5, accent);
            spr.drawPixel(cx, cy + 2, TFT_WHITE);
            break;
        }
        case 7: { // Tasks (Clipboard & Glowing Checkmark)
            spr.fillRoundRect(cx - 11, cy - 13, 22, 27, 3, T.surface);
            spr.drawRoundRect(cx - 12, cy - 14, 24, 29, 3, T.dim);
            spr.drawRoundRect(cx - 11, cy - 13, 22, 27, 3, color);
            spr.fillRoundRect(cx - 5, cy - 15, 10, 4, 1, accent);
            spr.drawFastHLine(cx - 6, cy - 5, 12, accent);
            spr.drawFastHLine(cx - 6, cy, 12, accent);
            spr.drawLine(cx - 7, cy + 6, cx - 4, cy + 9, color);
            spr.drawLine(cx - 4, cy + 9, cx + 5, cy - 1, color);
            spr.drawLine(cx - 7, cy + 7, cx - 4, cy + 10, color);
            spr.drawLine(cx - 4, cy + 10, cx + 5, cy, color);
            break;
        }
        case 8: { // Alarm (Twin Bell & Striker)
            spr.fillCircle(cx - 10, cy - 9, 4, accent);
            spr.fillCircle(cx + 10, cy - 9, 4, accent);
            spr.drawLine(cx - 4, cy - 13, cx + 4, cy - 13, color);
            spr.fillCircle(cx, cy + 1, 11, T.surface);
            spr.drawCircle(cx, cy + 1, 12, T.dim);
            spr.drawCircle(cx, cy + 1, 11, color);
            spr.drawLine(cx, cy + 1, cx, cy - 5, color);
            spr.drawLine(cx, cy + 1, cx + 5, cy + 1, accent);
            spr.drawLine(cx - 7, cy + 11, cx - 11, cy + 14, color);
            spr.drawLine(cx + 7, cy + 11, cx + 11, cy + 14, color);
            break;
        }
        case 9: { // Docker (3D Isometric Cargo Blocks)
            spr.fillRect(cx - 12, cy + 2, 11, 9, color);
            spr.drawRect(cx - 12, cy + 2, 11, 9, accent);
            spr.fillRect(cx + 1, cy + 2, 11, 9, color);
            spr.drawRect(cx + 1, cy + 2, 11, 9, accent);
            spr.fillRect(cx - 6, cy - 8, 12, 9, accent);
            spr.drawRect(cx - 6, cy - 8, 12, 9, color);
            spr.drawFastHLine(cx - 10, cy + 6, 7, TFT_WHITE);
            spr.drawFastHLine(cx + 3, cy + 6, 7, TFT_WHITE);
            break;
        }
        case 10: { // Media (Audio Disc & Controller)
            spr.drawCircle(cx, cy, 17, T.dim);
            spr.drawCircle(cx, cy, 16, color);
            spr.drawCircle(cx, cy, 15, accent);
            spr.fillTriangle(cx - 5, cy - 8, cx - 5, cy + 8, cx + 8, cy, color);
            spr.drawFastVLine(cx + 11, cy - 5, 10, accent);
            spr.drawFastVLine(cx + 13, cy - 3, 6, color);
            break;
        }
        case 11: { // Visualizer (Oscilloscope Sine Wave & Spectrum Grid)
            spr.drawCircle(cx, cy, 17, T.dim);
            spr.drawCircle(cx, cy, 16, color);
            spr.drawCircle(cx, cy, 15, accent);
            spr.drawFastHLine(cx - 13, cy, 26, T.dim);
            spr.drawFastVLine(cx, cy - 13, 26, T.dim);
            for (int16_t x = -12; x <= 12; x++) {
                int16_t y = (int16_t)(sinf((float)x * 0.35f) * 7.0f);
                spr.drawPixel(cx + x, cy - y, color);
                spr.drawPixel(cx + x, cy - y + 1, accent);
            }
            break;
        }
        case 12: { // Keys (>_ Terminal Switch)
            spr.fillRoundRect(cx - 13, cy - 13, 26, 26, 4, T.surface);
            spr.drawRoundRect(cx - 14, cy - 14, 28, 28, 4, T.dim);
            spr.drawRoundRect(cx - 13, cy - 13, 26, 26, 4, color);
            spr.drawRoundRect(cx - 10, cy - 10, 20, 20, 3, accent);
            spr.drawLine(cx - 5, cy - 4, cx - 1, cy, color);
            spr.drawLine(cx - 1, cy, cx - 5, cy + 4, color);
            spr.drawFastHLine(cx + 1, cy + 4, 6, color);
            break;
        }
        case 13: { // Quotes (Quotation Emblem)
            spr.drawCircle(cx, cy, 16, T.dim);
            spr.drawCircle(cx, cy, 15, accent);
            spr.fillCircle(cx - 6, cy - 2, 3, color);
            spr.drawLine(cx - 6, cy - 2, cx - 9, cy + 5, color);
            spr.fillCircle(cx + 4, cy - 2, 3, color);
            spr.drawLine(cx + 4, cy - 2, cx + 1, cy + 5, color);
            break;
        }
        case 14: { // GPIO Pin Bus Header
            spr.drawRoundRect(cx - 10, cy - 14, 20, 28, 3, color);
            spr.drawRoundRect(cx - 7, cy - 11, 14, 22, 2, accent);
            for (int8_t p = -8; p <= 8; p += 4) {
                spr.fillCircle(cx - 4, cy + p, 1, TFT_WHITE);
                spr.fillCircle(cx + 4, cy + p, 1, TFT_WHITE);
            }
            break;
        }
        default:
            spr.drawCircle(cx, cy, 14, color);
            break;
    }
}

static void drawLogoPixel(TFT_eSprite& spr, int16_t cx, int16_t cy, uint8_t idx, uint16_t color, uint16_t accent, const ThemePalette& T) {
    // 8-Bit Pixel Corners
    spr.fillRect(cx - 15, cy - 15, 3, 3, T.dim);
    spr.fillRect(cx + 13, cy - 15, 3, 3, T.dim);
    spr.fillRect(cx - 15, cy + 13, 3, 3, T.dim);
    spr.fillRect(cx + 13, cy + 13, 3, 3, T.dim);

    switch (idx) {
        case 0: { // Pixel Clock
            spr.drawRect(cx - 13, cy - 13, 26, 26, color);
            spr.drawRect(cx - 12, cy - 12, 24, 24, T.dim);
            spr.fillRect(cx - 1, cy - 10, 3, 11, color);
            spr.fillRect(cx - 1, cy - 1, 9, 3, accent);
            spr.fillRect(cx - 2, cy - 2, 5, 5, TFT_WHITE);
            break;
        }
        case 1: { // Pixel Weather
            spr.fillRect(cx + 4, cy - 10, 6, 6, accent);
            spr.fillRect(cx - 10, cy - 2, 8, 8, color);
            spr.fillRect(cx - 4, cy - 5, 10, 11, color);
            spr.fillRect(cx + 4, cy - 1, 8, 7, color);
            spr.fillRect(cx - 6, cy + 8, 3, 3, accent);
            spr.fillRect(cx + 2, cy + 8, 3, 3, accent);
            break;
        }
        case 2: { // Pixel Graph
            spr.drawFastVLine(cx - 12, cy - 12, 24, T.dim);
            spr.drawFastHLine(cx - 12, cy + 12, 24, T.dim);
            spr.fillRect(cx - 9, cy + 5, 4, 7, accent);
            spr.fillRect(cx - 3, cy, 4, 12, color);
            spr.fillRect(cx + 3, cy - 5, 4, 17, accent);
            spr.fillRect(cx + 9, cy - 10, 4, 22, color);
            break;
        }
        case 3: { // Pixel Network
            spr.fillRect(cx - 2, cy - 2, 5, 14, color);
            spr.fillRect(cx - 5, cy + 10, 11, 3, accent);
            spr.fillRect(cx - 8, cy - 6, 3, 3, accent);
            spr.fillRect(cx + 6, cy - 6, 3, 3, accent);
            spr.fillRect(cx - 12, cy - 11, 3, 3, color);
            spr.fillRect(cx + 10, cy - 11, 3, 3, color);
            break;
        }
        case 4: { // Pixel System Chip
            spr.fillRect(cx - 11, cy - 11, 23, 23, color);
            spr.fillRect(cx - 7, cy - 7, 15, 15, T.bg);
            spr.fillRect(cx - 4, cy - 4, 9, 9, accent);
            spr.fillRect(cx - 14, cy - 8, 3, 3, T.dim);
            spr.fillRect(cx - 14, cy + 6, 3, 3, T.dim);
            spr.fillRect(cx + 12, cy - 8, 3, 3, T.dim);
            spr.fillRect(cx + 12, cy + 6, 3, 3, T.dim);
            break;
        }
        case 5: { // Pixel Settings Gear
            spr.fillRect(cx - 10, cy - 4, 21, 9, color);
            spr.fillRect(cx - 4, cy - 10, 9, 21, color);
            spr.fillRect(cx - 7, cy - 7, 15, 15, color);
            spr.fillRect(cx - 3, cy - 3, 7, 7, T.bg);
            spr.fillRect(cx - 1, cy - 1, 3, 3, accent);
            break;
        }
        case 6: { // Pixel Pomodoro
            spr.fillRect(cx - 10, cy - 12, 21, 3, color);
            spr.fillRect(cx - 10, cy + 10, 21, 3, color);
            spr.fillRect(cx - 7, cy - 9, 15, 4, accent);
            spr.fillRect(cx - 4, cy - 5, 9, 3, accent);
            spr.fillRect(cx - 1, cy - 2, 3, 5, color);
            spr.fillRect(cx - 5, cy + 4, 11, 6, accent);
            break;
        }
        case 7: { // Pixel Tasks
            spr.fillRect(cx - 9, cy - 12, 19, 24, T.surface);
            spr.drawRect(cx - 10, cy - 13, 21, 26, color);
            spr.fillRect(cx - 4, cy - 14, 9, 3, accent);
            spr.fillRect(cx - 6, cy - 4, 3, 3, color);
            spr.drawFastHLine(cx - 1, cy - 3, 8, T.dim);
            spr.fillRect(cx - 6, cy + 2, 3, 3, accent);
            spr.drawFastHLine(cx - 1, cy + 3, 8, T.dim);
            break;
        }
        case 8: { // Pixel Alarm
            spr.fillRect(cx - 10, cy - 12, 6, 5, accent);
            spr.fillRect(cx + 5, cy - 12, 6, 5, accent);
            spr.fillRect(cx - 11, cy - 5, 23, 17, color);
            spr.fillRect(cx - 8, cy - 2, 17, 11, T.bg);
            spr.fillRect(cx - 1, cy - 1, 5, 2, accent);
            spr.fillRect(cx - 1, cy - 1, 2, 5, accent);
            break;
        }
        case 9: { // Pixel Docker Blocks
            spr.fillRect(cx - 10, cy + 1, 9, 8, color);
            spr.fillRect(cx + 2, cy + 1, 9, 8, color);
            spr.fillRect(cx - 4, cy - 8, 9, 8, accent);
            spr.drawRect(cx - 10, cy + 1, 9, 8, T.dim);
            spr.drawRect(cx + 2, cy + 1, 9, 8, T.dim);
            spr.drawRect(cx - 4, cy - 8, 9, 8, T.dim);
            break;
        }
        case 10: { // Pixel Media
            spr.fillRect(cx - 12, cy - 9, 25, 18, color);
            spr.fillRect(cx - 9, cy - 6, 19, 12, T.bg);
            spr.fillRect(cx - 6, cy - 3, 4, 4, accent);
            spr.fillRect(cx + 3, cy - 3, 4, 4, accent);
            spr.fillRect(cx - 1, cy - 2, 3, 5, TFT_WHITE);
            break;
        }
        case 11: { // Pixel Visualizer
            spr.fillRect(cx - 11, cy + 2, 3, 9, accent);
            spr.fillRect(cx - 6, cy - 3, 3, 14, color);
            spr.fillRect(cx - 1, cy - 8, 3, 19, accent);
            spr.fillRect(cx + 4, cy - 1, 3, 12, color);
            spr.fillRect(cx + 9, cy + 4, 3, 7, accent);
            break;
        }
        case 12: { // Pixel Macros
            spr.fillRect(cx - 12, cy - 12, 24, 24, T.surface);
            spr.drawRect(cx - 13, cy - 13, 26, 26, color);
            spr.fillRect(cx - 6, cy - 4, 3, 3, color);
            spr.fillRect(cx - 3, cy - 1, 3, 3, color);
            spr.fillRect(cx - 6, cy + 2, 3, 3, color);
            spr.fillRect(cx + 2, cy + 3, 6, 2, accent);
            break;
        }
        case 13: { // Pixel Quotes
            spr.fillRect(cx - 8, cy - 7, 5, 6, color);
            spr.fillRect(cx - 8, cy - 1, 2, 4, color);
            spr.fillRect(cx + 3, cy - 7, 5, 6, color);
            spr.fillRect(cx + 3, cy - 1, 2, 4, color);
            break;
        }
        case 14: { // Pixel GPIO Chip
            spr.drawRect(cx - 10, cy - 13, 20, 26, color);
            spr.fillRect(cx - 7, cy - 10, 14, 20, T.surface);
            for (int8_t p = -8; p <= 8; p += 4) {
                spr.fillRect(cx - 13, cy + p, 3, 2, accent);
                spr.fillRect(cx + 10, cy + p, 3, 2, accent);
            }
            break;
        }
        default:
            spr.fillRect(cx - 8, cy - 8, 16, 16, color);
            break;
    }
}

static void drawLogoMinimal(TFT_eSprite& spr, int16_t cx, int16_t cy, uint8_t idx, uint16_t color, uint16_t accent, const ThemePalette& T) {
    // Bauhaus Flat Smooth Disc Backdrop
    spr.fillCircle(cx, cy, 16, T.surface);

    switch (idx) {
        case 0: { // Minimal Clock
            spr.fillCircle(cx, cy, 13, color);
            spr.fillCircle(cx, cy, 10, T.bg);
            spr.fillRoundRect(cx - 1, cy - 7, 3, 8, 1, color);
            spr.fillRoundRect(cx - 1, cy - 1, 6, 3, 1, accent);
            break;
        }
        case 1: { // Minimal Weather
            spr.fillCircle(cx + 5, cy - 4, 6, accent);
            spr.fillCircle(cx - 5, cy + 3, 7, color);
            spr.fillCircle(cx + 2, cy + 2, 8, color);
            spr.fillRoundRect(cx - 9, cy + 4, 18, 7, 3, color);
            break;
        }
        case 2: { // Minimal Graph
            spr.fillRoundRect(cx - 10, cy + 3, 5, 9, 2, accent);
            spr.fillRoundRect(cx - 3, cy - 3, 5, 15, 2, color);
            spr.fillRoundRect(cx + 4, cy - 9, 5, 21, 2, accent);
            break;
        }
        case 3: { // Minimal Network
            spr.fillTriangle(cx - 6, cy + 12, cx + 6, cy + 12, cx, cy + 2, accent);
            spr.fillCircle(cx, cy + 1, 3, color);
            spr.drawCircle(cx, cy + 1, 7, color);
            spr.drawCircle(cx, cy + 1, 12, accent);
            break;
        }
        case 4: { // Minimal System
            spr.fillRoundRect(cx - 11, cy - 11, 22, 22, 4, color);
            spr.fillRoundRect(cx - 5, cy - 5, 10, 10, 2, T.bg);
            spr.fillCircle(cx, cy, 3, accent);
            break;
        }
        case 5: { // Minimal Settings
            spr.fillCircle(cx, cy, 12, color);
            spr.fillCircle(cx, cy, 5, T.bg);
            spr.fillCircle(cx, cy, 2, accent);
            break;
        }
        case 6: { // Minimal Pomodoro
            spr.fillTriangle(cx - 9, cy - 10, cx + 9, cy - 10, cx, cy - 1, color);
            spr.fillTriangle(cx - 9, cy + 10, cx + 9, cy + 10, cx, cy + 1, accent);
            break;
        }
        case 7: { // Minimal Tasks
            spr.fillRoundRect(cx - 9, cy - 11, 18, 22, 3, color);
            spr.fillRoundRect(cx - 7, cy - 9, 14, 18, 2, T.bg);
            spr.fillCircle(cx, cy, 4, accent);
            break;
        }
        case 8: { // Minimal Alarm
            spr.fillCircle(cx, cy + 2, 10, color);
            spr.fillCircle(cx, cy + 2, 7, T.bg);
            spr.fillCircle(cx - 7, cy - 7, 3, accent);
            spr.fillCircle(cx + 7, cy - 7, 3, accent);
            break;
        }
        case 9: { // Minimal Docker
            spr.fillRoundRect(cx - 10, cy - 10, 9, 9, 2, color);
            spr.fillRoundRect(cx + 2, cy - 10, 9, 9, 2, accent);
            spr.fillRoundRect(cx - 10, cy + 2, 9, 9, 2, accent);
            spr.fillRoundRect(cx + 2, cy + 2, 9, 9, 2, color);
            break;
        }
        case 10: { // Minimal Media
            spr.fillCircle(cx, cy, 13, color);
            spr.fillCircle(cx, cy, 6, T.bg);
            spr.fillTriangle(cx - 2, cy - 4, cx - 2, cy + 4, cx + 4, cy, accent);
            break;
        }
        case 11: { // Minimal Visualizer
            spr.drawFastHLine(cx - 12, cy, 24, T.dim);
            for (int16_t x = -10; x <= 10; x++) {
                int16_t y = (int16_t)(sinf((float)x * 0.38f) * 6.0f);
                spr.fillCircle(cx + x, cy - y, 1, color);
            }
            spr.fillCircle(cx - 4, cy - 6, 2, accent);
            spr.fillCircle(cx + 4, cy + 6, 2, accent);
            break;
        }
        case 12: { // Minimal Macros
            spr.fillRoundRect(cx - 12, cy - 12, 24, 24, 5, color);
            spr.fillRoundRect(cx - 10, cy - 10, 20, 20, 4, T.bg);
            spr.setTextSize(1);
            spr.setTextColor(accent);
            spr.drawString(">", cx - 5, cy - 4);
            break;
        }
        case 13: { // Minimal Quotes
            spr.fillCircle(cx - 5, cy, 4, color);
            spr.fillCircle(cx + 5, cy, 4, color);
            spr.fillTriangle(cx - 8, cy + 2, cx - 3, cy + 2, cx - 7, cy + 7, color);
            spr.fillTriangle(cx + 2, cy + 2, cx + 7, cy + 2, cx + 3, cy + 7, color);
            break;
        }
        case 14: { // Minimal GPIO Chip
            spr.fillRoundRect(cx - 9, cy - 13, 18, 26, 3, color);
            spr.fillRoundRect(cx - 6, cy - 10, 12, 20, 2, T.bg);
            spr.fillCircle(cx, cy, 3, accent);
            for (int8_t p = -7; p <= 7; p += 5) {
                spr.fillRect(cx - 11, cy + p, 2, 2, accent);
                spr.fillRect(cx + 9, cy + p, 2, 2, accent);
            }
            break;
        }
        default:
            spr.fillCircle(cx, cy, 12, color);
            break;
    }
}

static void drawLogoHUD(TFT_eSprite& spr, int16_t cx, int16_t cy, uint8_t idx, uint16_t color, uint16_t accent, const ThemePalette& T) {
    // Holographic Reticle Frame
    spr.drawFastHLine(cx - 16, cy - 16, 5, accent);
    spr.drawFastVLine(cx - 16, cy - 16, 5, accent);
    spr.drawFastHLine(cx + 12, cy - 16, 5, accent);
    spr.drawFastVLine(cx + 16, cy - 16, 5, accent);
    spr.drawFastHLine(cx - 16, cy + 16, 5, accent);
    spr.drawFastVLine(cx - 16, cy + 12, 5, accent);
    spr.drawFastHLine(cx + 12, cy + 16, 5, accent);
    spr.drawFastVLine(cx + 16, cy + 12, 5, accent);

    spr.drawFastHLine(cx - 14, cy, 3, T.dim);
    spr.drawFastHLine(cx + 12, cy, 3, T.dim);
    spr.drawFastVLine(cx, cy - 14, 3, T.dim);
    spr.drawFastVLine(cx, cy + 12, 3, T.dim);

    switch (idx) {
        case 0: { // HUD Chrono Reticle
            spr.drawCircle(cx, cy, 12, color);
            spr.drawCircle(cx, cy, 8, T.dim);
            spr.drawLine(cx, cy, cx + 7, cy - 7, accent);
            spr.fillCircle(cx, cy, 2, TFT_WHITE);
            break;
        }
        case 1: { // HUD Baro Radar
            spr.drawCircle(cx, cy, 11, color);
            spr.drawCircle(cx, cy, 6, accent);
            spr.drawLine(cx, cy, cx + 9, cy - 3, accent);
            spr.drawPixel(cx + 6, cy + 4, TFT_WHITE);
            break;
        }
        case 2: { // HUD Telemetry Scope
            spr.drawRect(cx - 11, cy - 11, 23, 23, T.dim);
            spr.drawLine(cx - 9, cy + 6, cx - 3, cy - 4, color);
            spr.drawLine(cx - 3, cy - 4, cx + 3, cy + 3, color);
            spr.drawLine(cx + 3, cy + 3, cx + 8, cy - 8, accent);
            spr.drawCircle(cx + 8, cy - 8, 2, TFT_WHITE);
            break;
        }
        case 3: { // HUD Satellite Beacon
            spr.drawCircle(cx, cy, 13, accent);
            spr.drawCircle(cx, cy, 9, color);
            spr.drawFastHLine(cx - 8, cy, 17, color);
            spr.drawFastVLine(cx, cy - 8, 17, color);
            spr.fillCircle(cx, cy, 2, TFT_WHITE);
            break;
        }
        case 4: { // HUD Core Reactor
            spr.drawRoundRect(cx - 11, cy - 11, 23, 23, 2, color);
            spr.drawCircle(cx, cy, 6, accent);
            spr.drawFastHLine(cx - 9, cy, 19, T.dim);
            spr.drawFastVLine(cx, cy - 9, 19, T.dim);
            spr.drawPixel(cx, cy, TFT_WHITE);
            break;
        }
        case 5: { // HUD Dial Reticle
            spr.drawCircle(cx, cy, 12, color);
            spr.drawCircle(cx, cy, 10, accent);
            for (int i = 0; i < 4; i++) {
                float a = i * 90.0f * 0.0174533f;
                spr.drawLine(cx + (int16_t)(6*cos(a)), cy + (int16_t)(6*sin(a)), cx + (int16_t)(10*cos(a)), cy + (int16_t)(10*sin(a)), color);
            }
            spr.fillCircle(cx, cy, 3, accent);
            break;
        }
        case 6: { // HUD Countdown Chrono
            spr.drawRect(cx - 10, cy - 10, 21, 21, color);
            spr.drawLine(cx - 7, cy - 7, cx + 7, cy + 7, accent);
            spr.drawLine(cx - 7, cy + 7, cx + 7, cy - 7, accent);
            spr.fillCircle(cx, cy, 2, TFT_WHITE);
            break;
        }
        case 7: { // HUD Mission Target
            spr.drawRect(cx - 10, cy - 12, 21, 25, color);
            spr.drawRect(cx - 6, cy - 6, 13, 13, accent);
            spr.drawLine(cx - 4, cy, cx - 1, cy + 3, TFT_WHITE);
            spr.drawLine(cx - 1, cy + 3, cx + 4, cy - 3, TFT_WHITE);
            break;
        }
        case 8: { // HUD Threat Alarm
            spr.drawCircle(cx, cy, 12, color);
            spr.drawCircle(cx, cy, 7, accent);
            spr.fillTriangle(cx - 4, cy + 3, cx + 4, cy + 3, cx, cy - 4, accent);
            spr.drawPixel(cx, cy, TFT_WHITE);
            break;
        }
        case 9: { // HUD Payload Grid
            spr.drawRect(cx - 11, cy - 11, 23, 23, color);
            spr.drawFastHLine(cx - 11, cy, 23, accent);
            spr.drawFastVLine(cx, cy - 11, 23, accent);
            spr.fillRect(cx - 8, cy - 8, 5, 5, accent);
            spr.fillRect(cx + 4, cy + 4, 5, 5, accent);
            break;
        }
        case 10: { // HUD Sonar Transducer
            spr.drawCircle(cx, cy, 13, color);
            spr.drawCircle(cx, cy, 9, accent);
            spr.drawCircle(cx, cy, 5, T.dim);
            spr.fillTriangle(cx - 2, cy - 4, cx - 2, cy + 4, cx + 4, cy, TFT_WHITE);
            break;
        }
        case 11: { // HUD Spectrum Oscilloscope
            spr.drawCircle(cx, cy, 13, color);
            spr.drawFastHLine(cx - 10, cy, 21, T.dim);
            spr.drawFastVLine(cx, cy - 10, 21, T.dim);
            for (int16_t x = -9; x <= 9; x += 2) {
                int16_t y = (int16_t)(sinf((float)x * 0.45f) * 6.0f);
                spr.drawPixel(cx + x, cy - y, accent);
            }
            break;
        }
        case 12: { // HUD Command Terminal
            spr.drawRoundRect(cx - 12, cy - 12, 24, 24, 3, color);
            spr.drawRect(cx - 9, cy - 9, 19, 19, T.dim);
            spr.drawLine(cx - 4, cy - 3, cx - 1, cy, accent);
            spr.drawLine(cx - 1, cy, cx - 4, cy + 3, accent);
            spr.drawFastHLine(cx + 1, cy + 3, 4, TFT_WHITE);
            break;
        }
        case 13: { // HUD Comms Datapad
            spr.drawCircle(cx, cy, 13, color);
            spr.drawCircle(cx, cy, 10, accent);
            spr.fillCircle(cx - 4, cy - 2, 2, TFT_WHITE);
            spr.fillCircle(cx + 4, cy - 2, 2, TFT_WHITE);
            spr.drawLine(cx - 4, cy - 2, cx - 6, cy + 3, TFT_WHITE);
            spr.drawLine(cx + 4, cy - 2, cx + 2, cy + 3, TFT_WHITE);
            break;
        }
        case 14: { // HUD GPIO Bus
            spr.drawRoundRect(cx - 11, cy - 13, 22, 26, 2, color);
            spr.drawRect(cx - 7, cy - 9, 14, 18, T.dim);
            spr.drawFastHLine(cx - 5, cy, 10, accent);
            spr.fillCircle(cx, cy, 2, TFT_WHITE);
            for (int8_t p = -8; p <= 8; p += 4) {
                spr.drawFastHLine(cx - 13, cy + p, 2, accent);
                spr.drawFastHLine(cx + 11, cy + p, 2, accent);
            }
            break;
        }
        default:
            spr.drawCircle(cx, cy, 12, color);
            break;
    }
}

// ── Master Icon Dispatcher based on g_cfg.iconStyle ──────────────────────────
static void drawBigAppLogo(TFT_eSprite& spr, int16_t cx, int16_t cy, uint8_t idx, uint16_t color, uint16_t accent) {
    const ThemePalette& T = theme();
    switch (g_cfg.iconStyle) {
        case ICON_STYLE_PIXEL:
            drawLogoPixel(spr, cx, cy, idx, color, accent, T);
            break;
        case ICON_STYLE_MINIMAL:
            drawLogoMinimal(spr, cx, cy, idx, color, accent, T);
            break;
        case ICON_STYLE_HUD:
            drawLogoHUD(spr, cx, cy, idx, color, accent, T);
            break;
        case ICON_STYLE_NEON:
        default:
            drawLogoNeon(spr, cx, cy, idx, color, accent, T);
            break;
    }
}

static float _rollerAnimY = 0.0f;

static void renderDrawer(AppBase** apps, uint8_t appCount) {
    const ThemePalette& T = theme();

    uint8_t visibleIndices[16];
    uint8_t visibleCount = 0;
    for (uint8_t i = 0; i < appCount; i++) {
        if ((g_cfg.appVisibleMask & (1 << i)) != 0) {
            visibleIndices[visibleCount++] = i;
        }
    }
    if (visibleCount == 0) {
        visibleIndices[0] = 0;
        visibleIndices[1] = 5;
        visibleCount = 2;
    }

    if (_drawerSel >= visibleCount) _drawerSel = 0;
    uint8_t currentRealIdx = visibleIndices[_drawerSel];

    // ── 1. Top Hero Showcase Card (y = 2 .. 84) ──────────────────────────────
    const int16_t heroX = 4;
    const int16_t heroY = 2;
    const int16_t heroW = TFT_W - 8;
    const int16_t heroH = 82;

    _spr.fillRoundRect(heroX, heroY, heroW, heroH, 4, T.surface);
    _spr.drawRoundRect(heroX, heroY, heroW, heroH, 4, T.primary);
    _spr.drawRoundRect(heroX + 1, heroY + 1, heroW - 2, heroH - 2, 3, T.secondary);

    const char* cat = apps[currentRealIdx]->getCategory();
    uint16_t catColor = T.primary;
    if (strcmp(cat, "Productivity") == 0) catColor = T.secondary;
    else if (strcmp(cat, "Tools") == 0)   catColor = T.accent;

    // Top Header: Category Tag + Index Indicator
    char catTag[20];
    snprintf(catTag, sizeof(catTag), "[%s]", cat);
    _spr.setTextSize(1);
    _spr.setTextColor(catColor);
    _spr.drawString(catTag, heroX + 6, heroY + 6);

    char idxBuf[12];
    snprintf(idxBuf, sizeof(idxBuf), "%02d/%02d", _drawerSel + 1, visibleCount);
    _spr.setTextColor(T.secondary);
    _spr.drawString(idxBuf, heroX + heroW - 6 - strlen(idxBuf) * 6, heroY + 6);

    // Big Neon Cyberpunk Vector Logo matching currentRealIdx
    drawBigAppLogo(_spr, heroX + 26, heroY + 44, currentRealIdx, T.primary, T.secondary);

    // Right side: App Title & Subtitle Badge dynamically from the app
    _spr.setTextSize(1);
    _spr.setTextColor(T.text);
    _spr.drawString(apps[currentRealIdx]->getTitle(), heroX + 50, heroY + 34);

    _spr.setTextColor(catColor);
    _spr.drawString(apps[currentRealIdx]->getDesc(), heroX + 50, heroY + 48);

    // Subtitle / Hint
    _spr.setTextColor(T.dim);
    _spr.drawString("> Launch", heroX + 50, heroY + 62);

    // ── 2. Linear Position Track & Progress Bar (y = 87 .. 91) ───────────────
    _spr.drawFastHLine(4, 87, TFT_W - 8, T.dim);
    float progPct = (visibleCount > 1) ? (float)_drawerSel / (visibleCount - 1) : 0.0f;
    int16_t trackW = TFT_W - 8;
    int16_t thumbW = max((int16_t)6, (int16_t)(trackW / visibleCount));
    int16_t thumbX = 4 + (int16_t)(progPct * (trackW - thumbW));
    _spr.fillRect(thumbX, 86, thumbW, 3, T.secondary);

    // ── 3. Bottom iPod-Style Vertical Roller Wheel (y = 93 .. 158) ───────────
    const float rowH = 21.0f;
    float targetRollerY = _drawerSel * rowH;
    // Smooth Linear Easing (Clean, direct & high precision response)
    _rollerAnimY += (targetRollerY - _rollerAnimY) * 0.45f;
    if (fabsf(targetRollerY - _rollerAnimY) < 0.05f) _rollerAnimY = targetRollerY;

    const int16_t rollerCenterY = 124; // Center slot for the selected item

    for (int8_t i = 0; i < visibleCount; i++) {
        float itemY = rollerCenterY + (i * rowH - _rollerAnimY);
        int16_t y = (int16_t)itemY;

        if (y < 88 || y > 156) continue;

        float distFromCenter = fabsf(itemY - rollerCenterY);
        bool isCurrent = (distFromCenter < 11.0f);

        uint8_t realIdx = visibleIndices[i];
        const char* name = apps[realIdx]->getTitle();
        const char* itemCat = apps[realIdx]->getCategory();

        uint16_t itemCatColor = T.primary;
        if (strcmp(itemCat, "Productivity") == 0) itemCatColor = T.secondary;
        else if (strcmp(itemCat, "Tools") == 0)   itemCatColor = T.accent;

        if (isCurrent) {
            // Selected Active Row: Highlighted Glowing Pill
            _spr.fillRoundRect(4, y - 9, TFT_W - 8, 19, 3, T.primary);
            _spr.drawRoundRect(4, y - 9, TFT_W - 8, 19, 3, T.secondary);

            _spr.setTextSize(1);
            _spr.setTextColor(T.bg);
            _spr.drawString(">", 8, y - 4);
            _spr.drawString(name, 20, y - 4);

            _spr.setTextColor(T.bg);
            _spr.drawString(itemCat, TFT_W - 10 - strlen(itemCat) * 6, y - 4);

        } else {
            // Adjacent Roller Slots: Receded Curvature
            _spr.setTextSize(1);
            _spr.setTextColor(T.dim);
            char rowBuf[24];
            snprintf(rowBuf, sizeof(rowBuf), "  %s", name);
            _spr.drawString(rowBuf, 14, y - 4);

            _spr.setTextColor(T.dim);
            char numBuf[8];
            snprintf(numBuf, sizeof(numBuf), "%02d", i + 1);
            _spr.drawString(numBuf, TFT_W - 10 - strlen(numBuf) * 6, y - 4);
        }
    }
}

static void renderQuickSettings() {
    const ThemePalette& T = theme();
    drawHeader("Quick Settings");

    const char* items[] = { "Theme", "Light", "Server", "About >" };
    for (int i = 0; i < 4; i++) {
        int16_t y = 24 + i * 28;
        bool sel = (i == _qsSel);

        _spr.fillRoundRect(4, y, TFT_W - 8, 24, 4, T.surface);
        if (sel) {
            _spr.drawRoundRect(4, y, TFT_W - 8, 24, 4, T.primary);
            _spr.drawRoundRect(5, y + 1, TFT_W - 10, 22, 3, T.secondary);
        } else {
            _spr.drawRoundRect(4, y, TFT_W - 8, 24, 4, T.dim);
        }

        _spr.setTextSize(1);
        _spr.setTextColor(sel ? T.primary : T.text);
        char lbl[24];
        snprintf(lbl, sizeof(lbl), "%s%s", sel ? "> " : "  ", items[i]);
        _spr.drawString(lbl, 8, y + 8);

        char val[24] = "";
        uint16_t valCol = T.secondary;
        if (i == 0) {
            strlcpy(val, THEMES[g_cfg.theme].name, sizeof(val));
            valCol = T.accent;
        } else if (i == 1) {
            snprintf(val, sizeof(val), "%d%%", (int)(g_cfg.brightness * 100 / 255));
            valCol = T.secondary;
        } else if (i == 2) {
            if (g_cfg.serverEnabled) {
                strlcpy(val, "ON", sizeof(val));
                valCol = T.secondary;
            } else {
                strlcpy(val, "OFF", sizeof(val));
                valCol = T.dim;
            }
        } else if (i == 3) {
            strlcpy(val, "Manual", sizeof(val));
            valCol = T.primary;
        }

        _spr.setTextColor(valCol);
        _spr.drawString(val, TFT_W - 14 - strlen(val) * 6, y + 8);
    }

    _spr.setTextColor(T.dim);
    _spr.setTextSize(1);
    _spr.drawString("< roll  > edit  BB:exit", 6, TFT_H - 10);
}

// ── About & Manual Screen (4 Pages) ──────────────────────────────────────────
static void renderAboutManual() {
    const ThemePalette& T = theme();
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Manual (%d/%d)", _aboutPage + 1, ABOUT_TOTAL_PAGES);
    drawHeader(hdr);

    if (_aboutPage == 0) {
        // Page 0: System Specs & Info
        drawCard(4, 22, TFT_W - 8, 122, "Device Specs");
        _spr.setTextSize(1);

        _spr.setTextColor(T.primary);
        _spr.drawString(NANODECK_NAME " v" NANODECK_VER, 10, 36);

        _spr.setTextColor(T.text);
        _spr.drawString("MCU: ESP32 240MHz", 10, 50);
        _spr.drawString("RAM: 320KB | 4MB Fls", 10, 64);

        char heap[24];
        snprintf(heap, sizeof(heap), "Free: %d kB", (int)(ESP.getFreeHeap() / 1024));
        _spr.drawString(heap, 10, 78);

        char ipStr[32];
        snprintf(ipStr, sizeof(ipStr), "IP: %s", WiFi.localIP().toString().c_str());
        _spr.setTextColor(T.secondary);
        _spr.drawString(ipStr, 10, 94);

        char themeStr[24];
        snprintf(themeStr, sizeof(themeStr), "Theme: %s", THEMES[g_cfg.theme].name);
        _spr.setTextColor(T.dim);
        _spr.drawString(themeStr, 10, 110);

    } else if (_aboutPage == 1) {
        // Page 1: Gesture Controls Manual
        drawCard(4, 22, TFT_W - 8, 122, "Hardware Controls");
        _spr.setTextSize(1);

        _spr.setTextColor(T.primary);
        _spr.drawString("[Left Click]", 10, 36);
        _spr.setTextColor(T.text);
        _spr.drawString("Next Widget/Option", 10, 48);

        _spr.setTextColor(T.primary);
        _spr.drawString("[Left Hold]", 10, 62);
        _spr.setTextColor(T.text);
        _spr.drawString("Prev Widget/Back", 10, 74);

        _spr.setTextColor(T.secondary);
        _spr.drawString("[Right Click]", 10, 88);
        _spr.setTextColor(T.text);
        _spr.drawString("Select / Trigger", 10, 100);

        _spr.setTextColor(T.secondary);
        _spr.drawString("[Right Hold / Both]", 10, 114);
        _spr.setTextColor(T.dim);
        _spr.drawString("Drawer / QuickSet", 10, 126);

    } else if (_aboutPage == 2) {
        // Page 2: Core Applications
        drawCard(4, 22, TFT_W - 8, 122, "12 Core Apps");
        _spr.setTextSize(1);
        _spr.setTextColor(T.primary);
        _spr.drawString("* System Suite:", 10, 36);
        _spr.setTextColor(T.text);
        _spr.drawString("Clock, Weath, Graph,", 10, 48);
        _spr.drawString("Network, Sysstat", 10, 58);

        _spr.setTextColor(T.secondary);
        _spr.drawString("* Productivity:", 10, 72);
        _spr.setTextColor(T.text);
        _spr.drawString("Pomo, Tasks, Alarm", 10, 84);

        _spr.setTextColor(T.accent);
        _spr.drawString("* Tools & Remote:", 10, 98);
        _spr.setTextColor(T.text);
        _spr.drawString("Docker, Media, Macro", 10, 110);
        _spr.drawString("Quotes, Web Dashboard", 10, 122);

    } else if (_aboutPage == 3) {
        // Page 3: Sensors & Intelligence
        drawCard(4, 22, TFT_W - 8, 122, "Sensors & Weather");
        _spr.setTextSize(1);

        _spr.setTextColor(T.primary);
        _spr.drawString("* BMP280 Sensor:", 10, 36);
        _spr.setTextColor(T.text);
        _spr.drawString("Barometer + Altitude", 10, 48);

        _spr.setTextColor(T.secondary);
        _spr.drawString("* DHT11 Sensor:", 10, 62);
        _spr.setTextColor(T.text);
        _spr.drawString("Temp + Humidity", 10, 74);

        _spr.setTextColor(T.accent);
        _spr.drawString("* Zambretti AI:", 10, 88);
        _spr.setTextColor(T.text);
        _spr.drawString("26-State Storm Pred.", 10, 100);

        _spr.setTextColor(T.dim);
        _spr.drawString("48h SPIFFS Log Buff", 10, 118);
    }

    // Page dots indicator
    for (uint8_t i = 0; i < ABOUT_TOTAL_PAGES; i++) {
        uint16_t c = (i == _aboutPage) ? T.primary : T.dim;
        _spr.fillCircle(TFT_W / 2 - (ABOUT_TOTAL_PAGES * 8) / 2 + i * 8 + 4, TFT_H - 8, 2, c);
    }
}

// ── OLED Status Bar Render (Fast, Event-Driven & Multi-Mode) ─────────────────
static void renderOledStatusBar(NavState state, AppBase* activeApp, AppBase** allApps = nullptr, uint8_t appCount = 0) {
    _oled.clearDisplay();

    // If stealth mode and no active toast, turn OLED completely off
    if (g_cfg.oledMode == OLED_MODE_OFF && !(millis() < _toastExpires && _toastMsg[0])) {
        if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
            _oled.display();
            xSemaphoreGive(g_i2cMtx);
        }
        return;
    }

    // Check toast priority overlay — suppress entirely when user is in Settings or Quick-Settings
    // so that changing OLED mode / theme doesn't show a confusing overlay notification
    bool inSettings = (state == NavState::QUICK_SETTINGS) ||
                      (activeApp && (strcmp(activeApp->getTitle(), "Settings") == 0));
    if (millis() < _toastExpires && _toastMsg[0] && !inSettings) {
        _oled.setTextSize(1);
        _oled.setTextWrap(false);
        _oled.setCursor(0, 4);
        _oled.print("[*] NanoDeck Alert");
        _oled.drawFastHLine(0, 16, OLED_WIDTH, SSD1306_WHITE);
        _oled.setTextSize(2);
        _oled.setCursor(0, 24);
        _oled.print(_toastMsg);
        _oled.setTextSize(1);
        _oled.setCursor(0, 52);
        _oled.print("~~~~~~~~~~~~~~~~~~~~~");
        if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
            _oled.display();
            xSemaphoreGive(g_i2cMtx);
        }
        return;
    }

    struct tm ti;
    bool hasTime = getLocalTime(&ti, 0);

    if (g_cfg.oledMode == OLED_MODE_CLOCK) {
        // ── OLED Mode 1: Live Digital Clock & Environmental Mini Dashboard ──
        if (hasTime) {
            char timeBuf[12];
            snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
            _oled.setTextSize(2);
            _oled.setCursor(0, 2);
            _oled.print(timeBuf);

            char dateBuf[20];
            const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
            snprintf(dateBuf, sizeof(dateBuf), "%s %02d/%02d", days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1);
            _oled.setTextSize(1);
            _oled.setCursor(128 - strlen(dateBuf) * 6, 4);
            _oled.print(dateBuf);
        } else {
            _oled.setTextSize(2);
            _oled.setCursor(0, 2);
            _oled.print("Clock Sync..");
        }

        _oled.drawFastHLine(0, 20, OLED_WIDTH, SSD1306_WHITE);

        char sensBuf[32];
        float tVal = g_cfg.tempUnitF ? (g_sensor.temperature * 1.8f + 32.0f) : g_sensor.temperature;
        snprintf(sensBuf, sizeof(sensBuf), "T:%.1f%s  H:%.0f%%  P:%.0f", tVal, g_cfg.tempUnitF ? "F" : "C", g_sensor.humidity, g_sensor.pressure);
        _oled.setTextSize(1);
        _oled.setCursor(0, 26);
        _oled.print(sensBuf);

        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        _oled.setCursor(0, 40);
        _oled.print("ZAM: ");
        _oled.print(fc);

        char netLine[32];
        snprintf(netLine, sizeof(netLine), "IP: %s", WiFi.localIP().toString().c_str());
        _oled.setCursor(0, 54);
        _oled.print(netLine);

    } else if (g_cfg.oledMode == OLED_MODE_SYS) {
        // ── OLED Mode 2: Live CPU, RAM, Disk & Network Telemetry ─────────────
        _oled.setTextSize(1);
        _oled.setCursor(0, 2);
        _oled.print("[SYSTEM TELEMETRY]");

        int32_t rssi = WiFi.RSSI();
        char rssiBuf[16]; snprintf(rssiBuf, sizeof(rssiBuf), "%ddBm", (int)rssi);
        _oled.setCursor(128 - strlen(rssiBuf) * 6, 2);
        _oled.print(rssiBuf);

        _oled.drawFastHLine(0, 14, OLED_WIDTH, SSD1306_WHITE);

        char cpuLine[32];
        snprintf(cpuLine, sizeof(cpuLine), "CPU:%2.0f%%  RAM:%2.0f%%", g_sysstat.cpuPercent, g_sysstat.ramPercent);
        _oled.setCursor(0, 18);
        _oled.print(cpuLine);

        char dskLine[32];
        snprintf(dskLine, sizeof(dskLine), "Disk:%2.0f%% Ping:%dms", g_sysstat.diskPercent, (int)g_net.pingLocal);
        _oled.setCursor(0, 30);
        _oled.print(dskLine);

        char netRxLine[32];
        snprintf(netRxLine, sizeof(netRxLine), "Rx:%.0f  Tx:%.0f kbps", g_sysstat.netRxKbps, g_sysstat.netTxKbps);
        _oled.setCursor(0, 42);
        _oled.print(netRxLine);

        char heapLine[32];
        snprintf(heapLine, sizeof(heapLine), "ESP Free: %u kB [OK]", (unsigned)(ESP.getFreeHeap() / 1024));
        _oled.setCursor(0, 54);
        _oled.print(heapLine);

    } else if (g_cfg.oledMode == OLED_MODE_MEDIA) {
        // ── OLED Mode 3: Animated Audio VU Meter & Media Track ───────────────
        _oled.setTextSize(1);
        _oled.setCursor(0, 2);
        _oled.print("[AUDIO VU METERS]");

        _oled.drawFastHLine(0, 14, OLED_WIDTH, SSD1306_WHITE);

        // Animated VU Needle Gauges
        float vuL = (sinf(millis() * 0.008f) + 1.0f) * 0.5f;
        float vuR = (cosf(millis() * 0.009f + 1.2f) + 1.0f) * 0.5f;

        _oled.setCursor(0, 20);
        _oled.print("L:");
        _oled.drawRect(16, 20, 96, 7, SSD1306_WHITE);
        _oled.fillRect(18, 22, (int16_t)(vuL * 92), 3, SSD1306_WHITE);

        _oled.setCursor(0, 32);
        _oled.print("R:");
        _oled.drawRect(16, 32, 96, 7, SSD1306_WHITE);
        _oled.fillRect(18, 34, (int16_t)(vuR * 92), 3, SSD1306_WHITE);

        _oled.setCursor(0, 46);
        _oled.print("BLE: Connected [HID]");
        _oled.setCursor(0, 55);
        _oled.print("< vol-  > play  hold> vol+");

    } else if (g_cfg.oledMode == OLED_MODE_GPIO) {
        // ── OLED Mode 4: Live GPIO Pin Logic Monitor ─────────────────────────
        _oled.setTextSize(1);
        _oled.setCursor(0, 2);
        _oled.print("[GPIO PIN MONITOR]");

        _oled.drawFastHLine(0, 14, OLED_WIDTH, SSD1306_WHITE);

        // Read ADC pins
        float v34 = (analogRead(34) / 4095.0f) * 3.3f;
        float v35 = (analogRead(35) / 4095.0f) * 3.3f;
        char adcLine[32];
        snprintf(adcLine, sizeof(adcLine), "P34:%.2fV  P35:%.2fV", v34, v35);
        _oled.setCursor(0, 18);
        _oled.print(adcLine);

        char busLine[32];
        snprintf(busLine, sizeof(busLine), "SDA:%d SCL:%d D25:%d D26:%d",
                 digitalRead(21), digitalRead(22), digitalRead(25), digitalRead(26));
        _oled.setCursor(0, 32);
        _oled.print(busLine);

        char keyLine[32];
        // PIN_SW_LEFT = 25, PIN_SW_RIGHT = 26 (matching config.h hardware defines)
        snprintf(keyLine, sizeof(keyLine), "KEY_L:%d  KEY_R:%d", digitalRead(25), digitalRead(26));
        _oled.setCursor(0, 44);
        _oled.print(keyLine);

        _oled.setCursor(0, 55);
        _oled.print("ESP32 BUS RUNNING OK");

    } else if (g_cfg.oledMode == OLED_MODE_NETWORK) {
        // ── OLED Mode 6: WiFi Status, RSSI bars, Ping & Server ───────────────
        _oled.setTextSize(1);
        _oled.setCursor(0, 0);
        _oled.print("[WIFI STATUS]");

        // RSSI bar graph (4 bars, right-aligned)
        int32_t rssi = WiFi.RSSI();
        uint8_t bars = (rssi > -55) ? 4 : (rssi > -65) ? 3 : (rssi > -75) ? 2 : (rssi > -85) ? 1 : 0;
        for (uint8_t i = 0; i < 4; i++) {
            uint8_t bh = (i + 1) * 3;
            uint8_t bx = 104 + i * 6;
            uint8_t by = 11 - bh;
            if (i < bars) _oled.fillRect(bx, by, 5, bh, SSD1306_WHITE);
            else          _oled.drawRect(bx, by, 5, bh, SSD1306_WHITE);
        }

        _oled.drawFastHLine(0, 14, OLED_WIDTH, SSD1306_WHITE);

        // IP and SSID
        char ipBuf[28];
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(ipBuf, sizeof(ipBuf), "IP: %s", WiFi.localIP().toString().c_str());
        } else {
            strlcpy(ipBuf, "WiFi: Offline", sizeof(ipBuf));
        }
        _oled.setCursor(0, 18);
        _oled.print(ipBuf);

        // RSSI numeric + ping
        char rssiBuf[32];
        snprintf(rssiBuf, sizeof(rssiBuf), "RSSI: %ddBm", (int)rssi);
        _oled.setCursor(0, 30);
        _oled.print(rssiBuf);

        char pingBuf[32];
        if (g_net.pingLocal >= 0) snprintf(pingBuf, sizeof(pingBuf), "Local: %dms  Net: %dms", (int)g_net.pingLocal, (int)g_net.pingNet);
        else                      strlcpy(pingBuf, "Ping: timeout", sizeof(pingBuf));
        _oled.setCursor(0, 42);
        _oled.print(pingBuf);

        // Server status
        char srvBuf[28];
        if (g_cfg.serverEnabled) snprintf(srvBuf, sizeof(srvBuf), "Srv: ON  %s:%d", g_cfg.serverIP, g_cfg.serverPort);
        else                      strlcpy(srvBuf, "Srv: OFF (Disabled)", sizeof(srvBuf));
        _oled.setCursor(0, 54);
        _oled.print(srvBuf);

    } else if (g_cfg.oledMode == OLED_MODE_POMODORO) {
        // ── OLED Mode 7: Live Pomodoro Timer Countdown ───────────────────────
        _oled.setTextSize(1);
        _oled.setCursor(0, 0);
        _oled.print("[POMODORO TIMER]");
        _oled.drawFastHLine(0, 12, OLED_WIDTH, SSD1306_WHITE);

        // Pomodoro is app index 6 — cast safely; allApps is always the full g_apps array
        AppPomodoro* pomo = (allApps && appCount > 6) ? static_cast<AppPomodoro*>(allApps[6]) : nullptr;
        uint32_t remMs  = pomo ? pomo->getRemaining()  : 0;
        bool     isWork = pomo ? pomo->isWorkPhase()   : true;
        bool     isRun  = pomo ? pomo->isRunning()     : false;
        uint8_t  sess   = pomo ? pomo->getSession()    : 0;

        // Big countdown in centre
        uint32_t secs = remMs / 1000;
        uint32_t mins = secs / 60; secs %= 60;
        char countBuf[10];
        snprintf(countBuf, sizeof(countBuf), "%02d:%02d", (int)mins, (int)secs);
        _oled.setTextSize(3);
        _oled.setCursor(16, 18);
        _oled.print(countBuf);

        _oled.setTextSize(1);
        // Phase label
        _oled.setCursor(0, 47);
        _oled.print(isWork ? "FOCUS" : "BREAK");
        // Running indicator
        _oled.setCursor(42, 47);
        _oled.print(isRun ? "[RUN]" : "[PAUSE]");
        // Session count
        char sessBuf[16];
        snprintf(sessBuf, sizeof(sessBuf), "S:%d", sess);
        _oled.setCursor(106, 47);
        _oled.print(sessBuf);

        // Progress bar across bottom
        uint32_t total = (uint32_t)(isWork ? g_cfg.pomWorkMin : g_cfg.pomBreakMin) * 60000UL;
        float pct = (total > 0) ? (float)remMs / total : 0.0f;
        int16_t fillW = (int16_t)(pct * (OLED_WIDTH - 4));
        _oled.drawRect(2, 57, OLED_WIDTH - 4, 6, SSD1306_WHITE);
        if (fillW > 0) _oled.fillRect(3, 58, fillW, 4, SSD1306_WHITE);

    } else {
        // ── OLED Mode 0: Contextual App Status & Hints (Default) ─────────────
        if (hasTime) {
            char buf[12];
            snprintf(buf, sizeof(buf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
            _oled.setTextSize(2);
            _oled.setCursor(0, 0);
            _oled.print(buf);
        } else {
            _oled.setTextSize(1);
            _oled.setCursor(0, 4);
            _oled.print("NanoDeck");
        }

        int32_t rssi = WiFi.RSSI();
        uint8_t bars = (rssi > -55) ? 4 : (rssi > -65) ? 3 : (rssi > -75) ? 2 : (rssi > -85) ? 1 : 0;
        for (uint8_t i = 0; i < 4; i++) {
            uint8_t bh = (i + 1) * 3;
            uint8_t bx = 110 + i * 5;
            uint8_t by = 14 - bh;
            if (i < bars) _oled.fillRect(bx, by, 4, bh, SSD1306_WHITE);
            else          _oled.drawRect(bx, by, 4, bh, SSD1306_WHITE);
        }

        _oled.setTextSize(1);
        _oled.setCursor(0, 18);
        char sensBuf[32];
        snprintf(sensBuf, sizeof(sensBuf), "%.1fC  %.0f%%  %.0fhPa",
                 g_sensor.temperature, g_sensor.humidity, g_sensor.pressure);
        _oled.print(sensBuf);

        if (hasTime) {
            char dateBuf[24];
            const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
            snprintf(dateBuf, sizeof(dateBuf), "%s %02d/%02d/%04d",
                     days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
            _oled.setCursor(0, 28);
            _oled.print(dateBuf);
        }

        _oled.drawFastHLine(0, 38, OLED_WIDTH, SSD1306_WHITE);

        _oled.setTextSize(1);
        _oled.setTextWrap(false);
        _oled.setCursor(0, 42);
        if (WiFi.status() == WL_CONNECTED) {
            char ipBuf[28];
            snprintf(ipBuf, sizeof(ipBuf), "IP: %s", WiFi.localIP().toString().c_str());
            _oled.print(ipBuf);
        } else if (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) {
            _oled.print("AP: NanoDeck-Setup");
        } else {
            _oled.print("WiFi: Connecting...");
        }

        _oled.setCursor(0, 53);
        if (g_cfg.serverEnabled) {
            char srvBuf[28];
            snprintf(srvBuf, sizeof(srvBuf), "Srv: %s", g_cfg.serverIP);
            _oled.print(srvBuf);
        } else {
            _oled.print("Server: OFF");
        }
    }

    if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        _oled.display();
        xSemaphoreGive(g_i2cMtx);
    }
}

void renderFrame(NavState state, AppBase* activeApp, int8_t currentAppIdx, AppBase** allApps, uint8_t appCount) {
    const ThemePalette& T = theme();
    _spr.fillSprite(T.bg);

    switch (state) {
        case NavState::HOME:
            renderHomeScreen();
            break;
        case NavState::DRAWER:
            renderDrawer(allApps, appCount);
            break;
        case NavState::IN_APP:
            if (activeApp) activeApp->renderTFT(_spr);
            break;
        case NavState::QUICK_SETTINGS:
            renderQuickSettings();
            break;
        case NavState::ABOUT_MANUAL:
            renderAboutManual();
            break;
    }

    // TFT display remains clean and distraction-free (messages shown on OLED only)
    _spr.pushSprite(0, 0);

    // Auto-Dim Inactivity Timer
    if (!_isDimmed && g_cfg.autoDimSec > 0 && _lastActivityMs > 0 && (millis() - _lastActivityMs > (uint32_t)g_cfg.autoDimSec * 1000UL)) {
        _isDimmed = true;
        uint8_t dimLvl = max((uint8_t)20, (uint8_t)(g_cfg.brightness * 0.15f));
        setBrightness(dimLvl);
    }

    struct tm ti;
    uint32_t sec = getLocalTime(&ti, 0) ? ti.tm_sec : (millis() / 1000);
    if (_oledNeedsRedraw || (sec != _lastOledSec) || (g_sensor.updatedAt != _lastOledSensor)) {
        _lastOledSec = sec;
        _lastOledSensor = g_sensor.updatedAt;
        _oledNeedsRedraw = false;
        renderOledStatusBar(state, activeApp, allApps, appCount);
    }
}

// ── Button Handlers for System UI ────────────────────────────────────────────
void onHomeButton(const ButtonEvent& ev) {
    if (ev.type == ButtonEvent::LEFT_SINGLE) {
        _homeWidgetIdx = (_homeWidgetIdx + 1) % 2;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::LEFT_HOLD) {
        _homeWidgetIdx = (_homeWidgetIdx + 2 - 1) % 2;
        _oledNeedsRedraw = true;
    }
}

int8_t onDrawerButton(const ButtonEvent& ev, uint8_t appCount) {
    uint8_t visibleIndices[16];
    uint8_t visibleCount = 0;
    for (uint8_t i = 0; i < appCount; i++) {
        if ((g_cfg.appVisibleMask & (1 << i)) != 0) {
            visibleIndices[visibleCount++] = i;
        }
    }
    if (visibleCount == 0) {
        visibleIndices[0] = 0;
        visibleIndices[1] = 5;
        visibleCount = 2;
    }

    if (ev.type == ButtonEvent::LEFT_SINGLE) {
        _drawerSel = (_drawerSel + 1) % visibleCount;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::LEFT_HOLD) {
        _drawerSel = (_drawerSel - 1 + visibleCount) % visibleCount;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        if (_drawerSel >= visibleCount) _drawerSel = 0;
        return visibleIndices[_drawerSel];
    }
    return -1;
}

int8_t onQuickSettingsButton(const ButtonEvent& ev) {
    if (ev.type == ButtonEvent::LEFT_SINGLE) {
        _qsSel = (_qsSel + 1) % 4;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::LEFT_HOLD) {
        _qsSel = (_qsSel - 1 + 4) % 4;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        if (_qsSel == 0) {
            g_cfg.theme = (ThemeId)((g_cfg.theme + 1) % THEME_COUNT);
            g_activeTheme = g_cfg.theme;
            StorageManager::saveConfig(g_cfg);
        } else if (_qsSel == 1) {
            g_cfg.brightness = (g_cfg.brightness + 64 > 255) ? 64 : g_cfg.brightness + 64;
            setBrightness(g_cfg.brightness);
            StorageManager::saveConfig(g_cfg);
        } else if (_qsSel == 2) {
            // Toggle Local Server
            g_cfg.serverEnabled = !g_cfg.serverEnabled;
            StorageManager::saveConfig(g_cfg);
            if (g_cfg.serverEnabled) {
                char msg[48];
                snprintf(msg, sizeof(msg), "Server ON: %s", g_cfg.serverIP);
                showToast(msg, 3000);
            } else {
                showToast("Server: OFF (Disabled)", 3000);
            }
        } else if (_qsSel == 3) {
            // Open About Manual
            return 1;
        }
        _oledNeedsRedraw = true;
    }
    return 0;
}

void onAboutManualButton(const ButtonEvent& ev) {
    if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        // Right button = Forward Page
        _aboutPage = (_aboutPage + 1) % ABOUT_TOTAL_PAGES;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::LEFT_SINGLE || ev.type == ButtonEvent::LEFT_HOLD) {
        // Left button = Backward Page
        _aboutPage = (_aboutPage + ABOUT_TOTAL_PAGES - 1) % ABOUT_TOTAL_PAGES;
        _oledNeedsRedraw = true;
    }
}

void setDrawerSelection(uint8_t sel) {
    _drawerSel = sel;
    _rollerAnimY = _drawerSel * 21.0f;
    _oledNeedsRedraw = true;
}

void resetDrawer() {
    _drawerSel = 0;
    _drawerScrollY = 0;
    _rollerAnimY = 0.0f;
    _oledNeedsRedraw = true;
}

void resetAboutManual() {
    _aboutPage = 0;
    _oledNeedsRedraw = true;
}

} // namespace DisplayManager
