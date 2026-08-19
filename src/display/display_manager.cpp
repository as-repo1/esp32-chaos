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
        // Smooth scroll based on millis()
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
        // Widget 0: Big Clock + Date + Zambretti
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

        // Mini Sensor Bar
        drawCard(4, 76, TFT_W - 8, 36, "Sensor Summary");
        char sensBuf[32];
        snprintf(sensBuf, sizeof(sensBuf), "%.1f C  %.0f%%", g_sensor.temperature, g_sensor.humidity);
        _spr.setTextColor(T.text);
        _spr.setTextSize(1);
        _spr.drawString(sensBuf, 12, 94);

        // Zambretti Forecast Badge
        const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
        _spr.fillRoundRect(4, 118, TFT_W - 8, 18, 3, T.surface);
        _spr.drawRoundRect(4, 118, TFT_W - 8, 18, 3, T.secondary);
        drawScrollingText(fc, 8, 123, TFT_W - 16, T.secondary, 1);

    } else if (_homeWidgetIdx == 1) {
        // Widget 1: System Quick Glance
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

    // Dots indicator for home widgets
    for (int i = 0; i < 2; i++) {
        uint16_t c = (i == _homeWidgetIdx) ? T.primary : T.dim;
        _spr.fillCircle(TFT_W / 2 - 6 + i * 12, TFT_H - 8, 2, c);
    }
}

static void renderDrawer(AppBase** apps, uint8_t appCount) {
    const ThemePalette& T = theme();
    drawHeader("App Drawer");

    // 3 Columns grid, 40px height per row
    const int16_t cols = 3;
    const int16_t cellW = (TFT_W - 8) / cols;
    const int16_t cellH = 38;

    // Auto-scroll vertically to keep selection visible
    int16_t selRow = _drawerSel / cols;
    int16_t targetScroll = selRow * (cellH + 4);
    if (targetScroll > _drawerScrollY + 80) _drawerScrollY = targetScroll - 80;
    if (targetScroll < _drawerScrollY)      _drawerScrollY = targetScroll;

    for (uint8_t i = 0; i < appCount; i++) {
        int16_t col = i % cols;
        int16_t row = i / cols;
        int16_t x = 4 + col * cellW;
        int16_t y = 22 + row * (cellH + 4) - _drawerScrollY;

        if (y < 16 || y > TFT_H) continue;

        bool sel = (i == _drawerSel);
        _spr.fillRoundRect(x, y, cellW - 2, cellH, 4, sel ? T.primary : T.surface);
        _spr.drawRoundRect(x, y, cellW - 2, cellH, 4, sel ? T.secondary : T.dim);

        // App Icon
        _spr.setTextColor(sel ? T.bg : T.primary);
        _spr.setTextSize(2);
        _spr.drawString(apps[i]->getIconChar(), x + cellW / 2 - 5, y + 4);

        // App Label
        _spr.setTextColor(sel ? T.bg : T.text);
        _spr.setTextSize(1);
        char lbl[8];
        strlcpy(lbl, apps[i]->getTitle(), sizeof(lbl));
        _spr.drawString(lbl, x + 3, y + 24);
    }
}

static void renderQuickSettings() {
    const ThemePalette& T = theme();
    drawHeader("Quick Settings");

    const char* items[] = { "Theme", "Brightness", "WiFi", "About" };
    for (int i = 0; i < 4; i++) {
        int16_t y = 24 + i * 28;
        bool sel = (i == _qsSel);

        _spr.fillRoundRect(4, y, TFT_W - 8, 24, 4, sel ? T.primary : T.surface);
        _spr.drawRoundRect(4, y, TFT_W - 8, 24, 4, sel ? T.secondary : T.dim);

        _spr.setTextSize(1);
        _spr.setTextColor(sel ? T.bg : T.text);
        _spr.drawString(items[i], 10, y + 8);

        // Values
        char val[16] = "";
        if (i == 0) strlcpy(val, THEMES[g_cfg.theme].name, sizeof(val));
        if (i == 1) snprintf(val, sizeof(val), "%d%%", (int)(g_cfg.brightness * 100 / 255));
        if (i == 2) strlcpy(val, WiFi.status() == WL_CONNECTED ? "OK" : "Disc", sizeof(val));
        if (i == 3) strlcpy(val, "v" NANODECK_VER, sizeof(val));

        _spr.setTextColor(sel ? T.bg : T.secondary);
        _spr.drawString(val, TFT_W - 14 - strlen(val) * 6, y + 8);
    }

    _spr.setTextColor(T.dim);
    _spr.setTextSize(1);
    _spr.drawString("< nav  > change  BB=exit", 4, TFT_H - 10);
}

// ── OLED Status Bar Render (Fast, Event-Driven) ──────────────────────────────
static void renderOledStatusBar(NavState state, AppBase* activeApp) {
    _oled.clearDisplay();

    struct tm ti;
    bool hasTime = getLocalTime(&ti);

    // Row 1: Time + WiFi RSSI Bars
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

    // Row 2: Sensors Summary
    _oled.setTextSize(1);
    _oled.setCursor(0, 18);
    char sensBuf[32];
    snprintf(sensBuf, sizeof(sensBuf), "%.1fC  %.0f%%  %.0fhPa",
             g_sensor.temperature, g_sensor.humidity, g_sensor.pressure);
    _oled.print(sensBuf);

    // Row 3: Date
    if (hasTime) {
        char dateBuf[24];
        const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        snprintf(dateBuf, sizeof(dateBuf), "%s %02d/%02d/%04d",
                 days[ti.tm_wday], ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        _oled.setCursor(0, 28);
        _oled.print(dateBuf);
    }

    _oled.drawFastHLine(0, 38, OLED_WIDTH, SSD1306_WHITE);

    // Row 4: Contextual Hints
    _oled.setCursor(0, 42);
    if (millis() < _toastExpires && _toastMsg[0]) {
        _oled.print(_toastMsg);
    } else if (state == NavState::IN_APP && activeApp) {
        _oled.print(activeApp->getOledHint());
        activeApp->renderOLED(_oled);
    } else if (state == NavState::DRAWER) {
        _oled.print("< nav  hold< back  > open");
    } else if (state == NavState::QUICK_SETTINGS) {
        _oled.print("< sel  > cycle  BB=exit");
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
    }

    // Toast overlay on TFT
    if (millis() < _toastExpires && _toastMsg[0]) {
        int16_t tw = strlen(_toastMsg) * 6 + 16;
        if (tw > TFT_W - 8) tw = TFT_W - 8;
        int16_t tx = (TFT_W - tw) / 2;
        _spr.fillRoundRect(tx, TFT_H - 24, tw, 20, 4, T.primary);
        _spr.drawRoundRect(tx, TFT_H - 24, tw, 20, 4, T.secondary);
        _spr.setTextColor(T.bg);
        _spr.setTextSize(1);
        _spr.drawString(_toastMsg, tx + 8, TFT_H - 18);
    }

    // Push complete frame in single fast SPI burst
    _spr.pushSprite(0, 0);

    // Event-driven OLED clock / status update
    struct tm ti;
    uint32_t sec = getLocalTime(&ti) ? ti.tm_sec : (millis() / 1000);
    if (_oledNeedsRedraw || (sec != _lastOledSec) || (g_sensor.updatedAt != _lastOledSensor)) {
        _lastOledSec = sec;
        _lastOledSensor = g_sensor.updatedAt;
        _oledNeedsRedraw = false;
        renderOledStatusBar(state, activeApp);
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

void onQuickSettingsButton(const ButtonEvent& ev) {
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
        }
        _oledNeedsRedraw = true;
    }
}

void resetDrawer() {
    _drawerSel = 0;
    _drawerScrollY = 0;
    _oledNeedsRedraw = true;
}

} // namespace DisplayManager
