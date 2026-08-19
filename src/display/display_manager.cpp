#include "display_manager.h"
#include <Wire.h>
#include <WiFi.h>
#include <time.h>
#include "../sensors/sensor_manager.h"
#include "../storage/storage_manager.h"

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
    {   // THEME_NATURE
        "Nature",
        RGB565(5,   15,  5),    // bg: forest shadow
        RGB565(80,  200, 80),   // primary: leaf green
        RGB565(230, 180, 60),   // secondary: warm amber
        RGB565(100, 220, 100),  // accent: bright spring green
        RGB565(240, 240, 220),  // text: off-white cream
        RGB565(130, 160, 130),  // dim: sage green
        RGB565(15,  35,  15),   // surface: moss card
    },
    {   // THEME_MINIMAL
        "Minimal",
        RGB565(18,  18,  22),   // bg: jet dark gray
        RGB565(220, 220, 220),  // primary: titanium white
        RGB565(100, 180, 255),  // secondary: accent sky blue
        RGB565(100, 180, 255),  // accent: sky blue
        RGB565(255, 255, 255),  // text: pure white
        RGB565(90,  90,  100),  // dim: neutral gray
        RGB565(30,  30,  38),   // surface: graphite card
    },
    {   // THEME_RETRO
        "Retro",
        RGB565(0,   0,   0),    // bg: true black (CRT)
        RGB565(255, 165, 0),    // primary: amber phosphor
        RGB565(0,   200, 0),    // secondary: green phosphor
        RGB565(255, 255, 0),    // accent: yellow phosphor
        RGB565(255, 165, 0),    // text: amber
        RGB565(140, 90,  0),    // dim: dark amber
        RGB565(15,  10,  0),    // surface: faint amber card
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

    // 3. Initialize Fast 400kHz I2C & OLED
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    if (_oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
        _oled.clearDisplay();
        _oled.setTextColor(SSD1306_WHITE);
        _oled.display();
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
    strlcpy(_toastMsg, msg, sizeof(_toastMsg));
    _toastExpires = millis() + durMs;
    _oledNeedsRedraw = true;
}

void showBoot() {
    const char* phases[] = { "Mounting SPIFFS...", "Loading Config...", "Init Sensors...", "Connecting WiFi...", "Ready!" };
    for (int p = 0; p < 5; p++) {
        _spr.fillSprite(THEMES[THEME_CYBERPUNK].bg);

        // Neon Logo
        _spr.setTextSize(2);
        _spr.setTextColor(THEMES[THEME_CYBERPUNK].primary);
        _spr.drawString("NANODECK", 16, 28);
        _spr.setTextSize(1);
        _spr.setTextColor(THEMES[THEME_CYBERPUNK].secondary);
        _spr.drawString("v" NANODECK_VER " dual-core", 22, 50);

        // Progress Bar
        drawProgressBar(14, 80, TFT_W - 28, 10, (p + 1) / 5.0f, THEMES[THEME_CYBERPUNK].primary);

        _spr.setTextColor(THEMES[THEME_CYBERPUNK].dim);
        _spr.drawString(phases[p], 14, 100);

        _spr.pushSprite(0, 0);

        _oled.clearDisplay();
        _oled.setCursor(0, 16);
        _oled.setTextSize(2);
        _oled.print("NanoDeck");
        _oled.setTextSize(1);
        _oled.setCursor(0, 36);
        _oled.print(phases[p]);
        _oled.display();

        delay(160);
    }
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
    bool hasTime = getLocalTime(&ti);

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

// ── Vector Mini App Logos (14x14) ───────────────────────────────────────────
static void drawMiniAppLogo(TFT_eSprite& spr, int16_t x, int16_t y, uint8_t idx, uint16_t color) {
    switch (idx) {
        case 0: // Clock (Minimal Dial & Hands)
            spr.drawCircle(x + 6, y + 6, 6, color);
            spr.drawFastVLine(x + 6, y + 2, 5, color);
            spr.drawFastHLine(x + 6, y + 6, 4, color);
            spr.drawPixel(x + 6, y + 6, color);
            break;
        case 1: // Weather (Sun + Cloud)
            spr.drawCircle(x + 9, y + 3, 2, color);
            spr.fillCircle(x + 4, y + 8, 3, color);
            spr.fillCircle(x + 8, y + 7, 4, color);
            spr.fillRoundRect(x + 2, y + 8, 10, 4, 2, color);
            break;
        case 2: // Graph (3 Step Bars)
            spr.fillRect(x + 1, y + 8, 2, 4, color);
            spr.fillRect(x + 5, y + 5, 2, 7, color);
            spr.fillRect(x + 9, y + 2, 2, 10, color);
            spr.drawFastHLine(x, y + 12, 12, color);
            break;
        case 3: // Net (WiFi Wave Arcs)
            spr.drawFastHLine(x + 1, y + 2, 11, color);
            spr.drawFastHLine(x + 3, y + 5, 7, color);
            spr.drawFastHLine(x + 5, y + 8, 3, color);
            spr.fillCircle(x + 6, y + 11, 1, color);
            break;
        case 4: // Stats (Microchip CPU)
            spr.drawRect(x + 2, y + 2, 9, 9, color);
            spr.fillRect(x + 4, y + 4, 5, 5, color);
            spr.drawFastHLine(x, y + 4, 2, color); spr.drawFastHLine(x, y + 7, 2, color);
            spr.drawFastHLine(x + 11, y + 4, 2, color); spr.drawFastHLine(x + 11, y + 7, 2, color);
            spr.drawFastVLine(x + 4, y, 2, color); spr.drawFastVLine(x + 7, y, 2, color);
            spr.drawFastVLine(x + 4, y + 11, 2, color); spr.drawFastVLine(x + 7, y + 11, 2, color);
            break;
        case 5: // Timer (Hourglass)
            spr.drawFastHLine(x + 1, y + 1, 11, color);
            spr.drawLine(x + 1, y + 1, x + 11, y + 11, color);
            spr.drawLine(x + 11, y + 1, x + 1, y + 11, color);
            spr.drawFastHLine(x + 1, y + 11, 11, color);
            spr.drawPixel(x + 6, y + 6, color);
            break;
        case 6: // Tasks (Checklist Box)
            spr.drawRoundRect(x + 1, y + 1, 11, 11, 2, color);
            spr.drawLine(x + 3, y + 6, x + 5, y + 9, color);
            spr.drawLine(x + 5, y + 9, x + 9, y + 3, color);
            break;
        case 7: // Alarm (Bell)
            spr.drawCircle(x + 6, y + 5, 4, color);
            spr.drawFastHLine(x + 2, y + 9, 9, color);
            spr.drawPixel(x + 6, y + 1, color);
            spr.drawPixel(x + 6, y + 11, color);
            break;
        case 8: // Docker (Cargo Blocks)
            spr.drawRect(x + 1, y + 2, 4, 4, color);
            spr.drawRect(x + 7, y + 2, 4, 4, color);
            spr.drawRect(x + 1, y + 7, 4, 4, color);
            spr.drawRect(x + 7, y + 7, 4, 4, color);
            break;
        case 9: // Media (Play Arrow)
            spr.fillTriangle(x + 3, y + 1, x + 3, y + 11, x + 11, y + 6, color);
            break;
        case 10: // Keys (>_ Prompt)
            spr.drawLine(x + 1, y + 3, x + 5, y + 6, color);
            spr.drawLine(x + 5, y + 6, x + 1, y + 9, color);
            spr.drawFastHLine(x + 7, y + 9, 4, color);
            break;
        case 11: // Quotes (Quotation Marks)
            spr.fillCircle(x + 3, y + 5, 2, color); spr.drawLine(x + 3, y + 5, x + 1, y + 9, color);
            spr.fillCircle(x + 8, y + 5, 2, color); spr.drawLine(x + 8, y + 5, x + 6, y + 9, color);
            break;
        default:
            spr.drawCircle(x + 6, y + 6, 5, color);
            break;
    }
}

static void renderDrawer(AppBase** apps, uint8_t appCount) {
    const ThemePalette& T = theme();

    static const char* MINIMAL_NAMES[] = {
        "Clock", "Weather", "Graph", "Net", "Stats", "Timer",
        "Tasks", "Alarm", "Docker", "Media", "Keys", "Quotes"
    };

    // ── Minimal Header: "· APPS ·" + "[03/12]" ──────────────────────────────
    _spr.fillRect(0, 0, TFT_W, 18, T.surface);
    _spr.drawFastHLine(0, 18, TFT_W, T.dim);

    _spr.setTextSize(1);
    _spr.setTextColor(T.text);
    _spr.drawString("· APPS ·", 6, 5);

    char countBuf[12];
    snprintf(countBuf, sizeof(countBuf), "%02d/%02d", _drawerSel + 1, appCount);
    _spr.setTextColor(T.dim);
    _spr.drawString(countBuf, TFT_W - 6 - strlen(countBuf) * 6, 5);

    // ── Minimalist 2-Column Grid (56x30 cards) ──────────────────────────────
    const int16_t cols = 2;
    const int16_t totalRows = (appCount + cols - 1) / cols;
    const int16_t cellW = 56;
    const int16_t cellH = 30;
    const int16_t gapX = 4;
    const int16_t gapY = 4;
    const int16_t gridStartY = 23;

    int16_t selRow = _drawerSel / cols;
    int16_t topRow = 0;
    if (selRow <= 1)                  topRow = 0;
    else if (selRow >= totalRows - 2) topRow = totalRows - 3;
    else                              topRow = selRow - 1;
    if (topRow < 0) topRow = 0;

    int16_t targetScrollY = topRow * (cellH + gapY);
    _drawerScrollY = targetScrollY;

    for (uint8_t i = 0; i < appCount; i++) {
        int16_t col = i % cols;
        int16_t row = i / cols;
        int16_t x = 4 + col * (cellW + gapX);
        int16_t y = gridStartY + row * (cellH + gapY) - _drawerScrollY;

        if (y < 20 || y + cellH > 130) continue;

        bool sel = (i == _drawerSel);
        const char* cat = apps[i]->getCategory();
        uint16_t catColor = T.primary;
        if (strcmp(cat, "Productivity") == 0) catColor = T.secondary;
        else if (strcmp(cat, "Tools") == 0)   catColor = T.accent;

        const char* minName = (i < 12) ? MINIMAL_NAMES[i] : apps[i]->getTitle();

        if (sel) {
            // Selected Minimal Card
            _spr.fillRoundRect(x, y, cellW, cellH, 3, T.primary);
            _spr.drawRoundRect(x, y, cellW, cellH, 3, T.secondary);

            // Active indicator bar
            _spr.fillRect(x + 2, y + 6, 2, cellH - 12, T.bg);

            // Mini Logo in high contrast
            drawMiniAppLogo(_spr, x + 7, y + 8, i, T.bg);

            // Minimal Name
            _spr.setTextSize(1);
            _spr.setTextColor(T.bg);
            _spr.drawString(minName, x + 23, y + 11);

        } else {
            // Unselected Minimal Card
            _spr.fillRoundRect(x, y, cellW, cellH, 3, T.surface);
            _spr.drawRoundRect(x, y, cellW, cellH, 3, T.dim);

            // Mini Logo in Category Color
            drawMiniAppLogo(_spr, x + 7, y + 8, i, catColor);

            // Minimal Name
            _spr.setTextSize(1);
            _spr.setTextColor(T.text);
            _spr.drawString(minName, x + 23, y + 11);
        }
    }

    // ── Slim Vertical Scroll Track ──────────────────────────────────────────
    const int16_t sbX = TFT_W - 3;
    const int16_t sbY = gridStartY;
    const int16_t sbH = 3 * (cellH + gapY) - gapY;
    _spr.drawFastVLine(sbX, sbY, sbH, T.dim);
    int16_t thumbH = sbH / 3;
    int16_t thumbY = sbY + (int16_t)((float)topRow / (totalRows - 3) * (sbH - thumbH));
    _spr.fillRect(sbX - 1, thumbY, 3, thumbH, T.secondary);

    // ── Minimal Bottom Focus Inspector ──────────────────────────────────────
    const int16_t inspY = 130;
    const int16_t inspH = 26;
    _spr.fillRoundRect(4, inspY, TFT_W - 8, inspH, 3, T.surface);
    _spr.drawRoundRect(4, inspY, TFT_W - 8, inspH, 3, T.dim);

    if (_drawerSel < appCount) {
        _spr.setTextSize(1);
        _spr.setTextColor(T.primary);
        const char* selName = (_drawerSel < 12) ? MINIMAL_NAMES[_drawerSel] : apps[_drawerSel]->getTitle();
        char titleBuf[20];
        snprintf(titleBuf, sizeof(titleBuf), "%s", selName);
        _spr.drawString(titleBuf, 8, inspY + 4);

        _spr.setTextColor(T.dim);
        char catTag[16];
        snprintf(catTag, sizeof(catTag), "%s", apps[_drawerSel]->getCategory());
        _spr.drawString(catTag, TFT_W - 10 - strlen(catTag) * 6, inspY + 4);

        _spr.setTextColor(T.text);
        drawScrollingText(apps[_drawerSel]->getDesc(), 8, inspY + 15, TFT_W - 20, T.text, 1);
    }
}

static void renderQuickSettings() {
    const ThemePalette& T = theme();
    drawHeader("Quick Settings");

    const char* items[] = { "Theme", "Brightness", "Local Srv", "About >" };
    for (int i = 0; i < 4; i++) {
        int16_t y = 24 + i * 28;
        bool sel = (i == _qsSel);

        _spr.fillRoundRect(4, y, TFT_W - 8, 24, 4, sel ? T.primary : T.surface);
        _spr.drawRoundRect(4, y, TFT_W - 8, 24, 4, sel ? T.secondary : T.dim);

        _spr.setTextSize(1);
        _spr.setTextColor(sel ? T.bg : T.text);
        _spr.drawString(items[i], 10, y + 8);

        char val[24] = "";
        uint16_t valCol = T.secondary;
        if (i == 0) strlcpy(val, THEMES[g_cfg.theme].name, sizeof(val));
        if (i == 1) snprintf(val, sizeof(val), "%d%%", (int)(g_cfg.brightness * 100 / 255));
        if (i == 2) {
            if (g_cfg.serverEnabled) {
                strlcpy(val, g_cfg.serverIP, sizeof(val));
                valCol = T.secondary;
            } else {
                strlcpy(val, "OFF", sizeof(val));
                valCol = T.dim;
            }
        }
        if (i == 3) strlcpy(val, "Manual", sizeof(val));

        _spr.setTextColor(sel ? T.bg : valCol);
        _spr.drawString(val, TFT_W - 14 - strlen(val) * 6, y + 8);
    }

    _spr.setTextColor(T.dim);
    _spr.setTextSize(1);
    _spr.drawString("< nav  > sel/edit  BB=exit", 4, TFT_H - 10);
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

// ── OLED Status Bar Render (Fast, Event-Driven) ──────────────────────────────
static void renderOledStatusBar(NavState state, AppBase* activeApp, AppBase** allApps = nullptr, uint8_t appCount = 0) {
    _oled.clearDisplay();

    struct tm ti;
    bool hasTime = getLocalTime(&ti);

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

    _oled.setCursor(0, 42);
    if (millis() < _toastExpires && _toastMsg[0]) {
        _oled.setTextSize(1);
        _oled.print("[*] ");
        _oled.print(_toastMsg);
        _oled.setCursor(0, 53);
        _oled.print("~~~~~~~~~~~~~~~~~~~~~");
    } else if (state == NavState::IN_APP && activeApp) {
        _oled.print(activeApp->getOledHint());
        activeApp->renderOLED(_oled);
    } else if (state == NavState::DRAWER) {
        if (allApps && _drawerSel < appCount) {
            char oledBuf[32];
            snprintf(oledBuf, sizeof(oledBuf), "[%s] %s", allApps[_drawerSel]->getCategory(), allApps[_drawerSel]->getTitle());
            _oled.print(oledBuf);
        } else {
            _oled.print("< nav  hold< back  > open");
        }
        _oled.setCursor(0, 52);
        _oled.print("< nav   hold< back   > open");
    } else if (state == NavState::QUICK_SETTINGS) {
        _oled.print("< sel  > cycle  BB=exit");
    } else if (state == NavState::ABOUT_MANUAL) {
        char manualBuf[24];
        snprintf(manualBuf, sizeof(manualBuf), "Manual  [Page %d/%d]", _aboutPage + 1, ABOUT_TOTAL_PAGES);
        _oled.print(manualBuf);
        _oled.setCursor(0, 52);
        _oled.print("< Prev   Next >   BB=Back");
    } else {
        _oled.print("< widget  hold> drawer");
        _oled.setCursor(0, 52);
        _oled.print("Both-Btn = QuickSettings");
    }

    _oled.display();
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

    struct tm ti;
    uint32_t sec = getLocalTime(&ti) ? ti.tm_sec : (millis() / 1000);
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
    if (ev.type == ButtonEvent::LEFT_SINGLE) {
        _drawerSel = (_drawerSel + 1) % appCount;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::LEFT_HOLD) {
        _drawerSel = (_drawerSel - 1 + appCount) % appCount;
        _oledNeedsRedraw = true;
    } else if (ev.type == ButtonEvent::RIGHT_SINGLE) {
        return _drawerSel;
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

void resetDrawer() {
    _drawerSel = 0;
    _drawerScrollY = 0;
    _oledNeedsRedraw = true;
}

void resetAboutManual() {
    _aboutPage = 0;
    _oledNeedsRedraw = true;
}

} // namespace DisplayManager
