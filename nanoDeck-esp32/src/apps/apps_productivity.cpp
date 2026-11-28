#include "apps_productivity.h"
#include "../display/display_manager.h"
#include "../storage/storage_manager.h"
#include <time.h>
#include <cmath>
#include <WiFi.h>

// ══════════════════════════════════════════════════════════════════════════════
// AppPomodoro
// ══════════════════════════════════════════════════════════════════════════════
void AppPomodoro::_reset() {
    _running = false;
    _phase = WORK;
    _remaining = (uint32_t)g_cfg.pomWorkMin * 60000UL;
}

void AppPomodoro::_update() {
    if (!_running) return;
    uint32_t now = millis();
    uint32_t dt = now - _lastTick;
    _lastTick = now;

    if (_remaining <= dt) {
        _remaining = 0;
        _running = false;
        if (_phase == WORK) {
            _session++;
            _phase = BREAK;
            _remaining = (uint32_t)g_cfg.pomBreakMin * 60000UL;
            DisplayManager::showToast("Work done! Break time!", 4000);
        } else {
            _phase = WORK;
            _remaining = (uint32_t)g_cfg.pomWorkMin * 60000UL;
            DisplayManager::showToast("Break over! Press > to Focus!", 4000);
        }
        // Timer stops at phase boundary — user must press > to start next phase
    } else {
        _remaining -= dt;
    }
}

void AppPomodoro::onEnter() {
    if (_remaining == 0) _reset();
    _lastTick = millis();
}

void AppPomodoro::onButtonRight(bool isLong) {
    if (isLong) {
        _reset();
        DisplayManager::showToast("Timer reset");
    } else {
        _running = !_running;
        _lastTick = millis();
        DisplayManager::showToast(_running ? "Timer started!" : "Paused");
    }
}

void AppPomodoro::renderTFT(TFT_eSprite& spr) {
    _update();
    const ThemePalette& T = theme();
    DisplayManager::drawHeader(_phase == WORK ? "Pomodoro - Focus" : "Pomodoro - Break");

    uint32_t total = (uint32_t)(_phase == WORK ? g_cfg.pomWorkMin : g_cfg.pomBreakMin) * 60000UL;
    float pct = total > 0 ? (float)_remaining / total : 0.0f;

    // Smooth Ring Arc in offscreen sprite
    int16_t cx = TFT_W / 2, cy = 76, r = 36;
    spr.fillCircle(cx, cy, r, T.surface);
    spr.drawCircle(cx, cy, r, T.dim);

    float angle = pct * 360.0f;
    uint16_t col = (_phase == WORK) ? T.primary : T.secondary;
    for (int16_t deg = 0; deg < (int16_t)angle; deg += 3) {
        float rad = (deg - 90) * 0.0174532925f; // M_PI / 180
        int16_t px = cx + (int16_t)(r * cos(rad));
        int16_t py = cy + (int16_t)(r * sin(rad));
        spr.fillCircle(px, py, 2, col);
    }
    spr.fillCircle(cx, cy, r - 6, T.bg);

    // Countdown Text
    uint32_t secs = _remaining / 1000;
    uint32_t mins = secs / 60;
    secs %= 60;
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", (int)mins, (int)secs);
    spr.setTextSize(2);
    spr.setTextColor(_running ? T.primary : T.dim);
    spr.drawString(buf, cx - 28, cy - 8);

    // Status & Session
    spr.setTextSize(1);
    spr.setTextColor(T.dim);
    spr.drawString(_running ? "Running" : "Paused", cx - 20, cy + 12);

    char sess[20];
    snprintf(sess, sizeof(sess), "Completed: %d", _session);
    spr.setTextColor(T.secondary);
    spr.drawString(sess, (TFT_W - strlen(sess) * 6) / 2, 122);

    DisplayManager::drawProgressBar(10, 134, TFT_W - 20, 7, pct, col);

    spr.setTextColor(T.dim);
    spr.drawString("> toggle  hold> rst", 4, TFT_H - 10);
}

void AppPomodoro::renderOLED(Adafruit_SSD1306& oled) {
    // NOTE: _update() is called once per frame in renderTFT; do NOT call it here
    uint32_t secs = _remaining / 1000;
    uint32_t mins = secs / 60; secs %= 60;
    oled.setCursor(0, 52);
    oled.setTextSize(1);
    char buf[32];
    snprintf(buf, sizeof(buf), "%s %02d:%02d %s",
             _phase == WORK ? "Work" : "Brk", (int)mins, (int)secs,
             _running ? "" : "(pause)");
    oled.print(buf);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppTasks
// ══════════════════════════════════════════════════════════════════════════════
void AppTasks::onEnter() { _sel = 0; }

void AppTasks::onButtonLeft(bool isHold) {
    if (g_cfg.taskCount == 0) return;
    if (isHold) _sel = (_sel - 1 + g_cfg.taskCount) % g_cfg.taskCount;
    else        _sel = (_sel + 1) % g_cfg.taskCount;
}

void AppTasks::onButtonRight(bool isLong) {
    if (g_cfg.taskCount == 0) return;
    g_cfg.taskDone[_sel] = !g_cfg.taskDone[_sel];
    DisplayManager::showToast(g_cfg.taskDone[_sel] ? "Task completed!" : "Task marked undone");
    StorageManager::saveConfig(g_cfg);
}

void AppTasks::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    uint8_t done = 0;
    for (int i = 0; i < g_cfg.taskCount; i++) if (g_cfg.taskDone[i]) done++;
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Notepad [%d/%d]", done, g_cfg.taskCount);
    DisplayManager::drawHeader(hdr);

    // Square Notepad Frame (x=4, y=20, w=120, h=124)
    const int16_t padX = 4, padY = 20, padW = TFT_W - 8, padH = 124;
    spr.fillRect(padX, padY, padW, padH, T.surface);
    spr.drawRect(padX, padY, padW, padH, T.primary);
    spr.drawRect(padX + 1, padY + 1, padW - 2, padH - 2, T.dim);

    // Top progress bar inside notepad header
    float pct = (g_cfg.taskCount > 0) ? (float)done / g_cfg.taskCount : 0.0f;
    DisplayManager::drawProgressBar(padX + 4, padY + 4, padW - 8, 4, pct, T.secondary);

    if (g_cfg.taskCount == 0) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("Notepad is empty", padX + 12, padY + 36);
        spr.drawString("Add notes via web", padX + 12, padY + 52);
        spr.setTextColor(T.secondary);
        char ipHint[32];
        snprintf(ipHint, sizeof(ipHint), "IP: %s", WiFi.localIP().toString().c_str());
        spr.drawString(ipHint, padX + 12, padY + 70);
    } else {
        uint8_t start = (_sel > 3) ? _sel - 3 : 0;
        for (uint8_t i = start; i < g_cfg.taskCount && i < start + 5; i++) {
            int16_t rowY = padY + 12 + (i - start) * 21;
            bool sel = (i == (uint8_t)_sel);

            // Ruled line at bottom of each note row
            spr.drawFastHLine(padX + 4, rowY + 19, padW - 8, T.bg);

            // Highlight selected row with subtle background & cursor
            if (sel) {
                spr.fillRect(padX + 2, rowY, padW - 4, 19, T.bg);
                spr.drawRect(padX + 2, rowY, padW - 4, 19, T.secondary);
            }

            // Checkbox / Bullet box
            uint16_t cbCol = g_cfg.taskDone[i] ? T.secondary : (sel ? T.primary : T.dim);
            spr.drawRect(padX + 6, rowY + 4, 11, 11, cbCol);
            if (g_cfg.taskDone[i]) {
                spr.fillRect(padX + 8, rowY + 6, 7, 7, T.secondary);
            }

            // Text Label
            spr.setTextSize(1);
            spr.setTextColor(g_cfg.taskDone[i] ? T.dim : (sel ? T.primary : T.text));
            char label[16];
            strlcpy(label, g_cfg.tasks[i], sizeof(label));
            spr.drawString(label, padX + 22, rowY + 6);
        }
    }

    // Bottom Navigation Help
    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("< roll  > check  BB:exit", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppAlarm
// ══════════════════════════════════════════════════════════════════════════════
void AppAlarm::onButtonLeft(bool isHold) {
    if (isHold) _field = (_field - 1 + 3) % 3;
    else        _field = (_field + 1) % 3;
}

void AppAlarm::onButtonRight(bool isLong) {
    if (_field == 0) g_cfg.alarm.hour   = (g_cfg.alarm.hour   + 1) % 24;
    if (_field == 1) g_cfg.alarm.minute = (g_cfg.alarm.minute + 5) % 60;
    if (_field == 2) g_cfg.alarm.enabled = !g_cfg.alarm.enabled;
    StorageManager::saveConfig(g_cfg);
}

void AppAlarm::checkAlarm() {
    if (!g_cfg.alarm.enabled) return;
    struct tm ti;
    if (!getLocalTime(&ti, 0)) return;

    static bool  _alarmFired = false;
    static int   _alarmLastMin = -1;

    // Reset fired flag when we're outside the alarm minute
    if (ti.tm_hour != g_cfg.alarm.hour || ti.tm_min != g_cfg.alarm.minute) {
        _alarmFired = false;
        _alarmLastMin = -1;
        return;
    }

    // Fire once per alarm minute, only in the first 5 seconds
    if (ti.tm_sec < 5 && !_alarmFired) {
        _alarmFired = true;
        _alarmLastMin = ti.tm_min;
        DisplayManager::showToast("!!! ALARM WAKE UP !!!", 5000);
    }
}

void AppAlarm::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Alarm");

    // Hours
    char hh[4]; snprintf(hh, sizeof(hh), "%02d", g_cfg.alarm.hour);
    spr.setTextSize(3);
    spr.setTextColor((_field == 0) ? T.primary : T.text);
    spr.drawString(hh, 18, 38);

    spr.setTextColor(T.dim);
    spr.drawString(":", 54, 38);

    // Minutes
    char mm[4]; snprintf(mm, sizeof(mm), "%02d", g_cfg.alarm.minute);
    spr.setTextColor((_field == 1) ? T.primary : T.text);
    spr.drawString(mm, 68, 38);

    // Enabled switch
    DisplayManager::drawCard(4, 76, TFT_W - 8, 32, "Status");
    spr.setTextSize(1);
    spr.setTextColor((_field == 2) ? T.primary : T.dim);
    spr.drawString("Alarm:", 12, 92);
    spr.setTextColor(g_cfg.alarm.enabled ? T.secondary : T.dim);
    spr.drawString(g_cfg.alarm.enabled ? "ACTIVE (ON)" : "DISABLED (OFF)", 56, 92);

    struct tm ti;
    if (getLocalTime(&ti, 0)) {
        char cur[24];
        snprintf(cur, sizeof(cur), "Now: %02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextColor(T.dim);
        spr.drawString(cur, 8, 118);
    }

    spr.setTextColor(T.dim);
    spr.drawString("< field  > change", 4, TFT_H - 10);
}
// ══════════════════════════════════════════════════════════════════════════════
// AppReader
// ══════════════════════════════════════════════════════════════════════════════
#include <SPIFFS.h>

void AppReader::onEnter() {
    _offset = 0;
    _loaded = false;
    _fileName = "/note.txt";
}

void AppReader::onButtonLeft(bool isHold) {
    if (isHold) _offset = 0;
    else if (_offset > 0) _offset--;
}

void AppReader::onButtonRight(bool isLong) {
    _offset++;
}

void AppReader::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Reader [Pg %d]", _offset + 1);
    DisplayManager::drawHeader(hdr);

    const int16_t cardX = 2, cardY = 18, cardW = TFT_W - 4, cardH = 126;
    spr.fillRect(cardX, cardY, cardW, cardH, T.surface);
    spr.drawRect(cardX, cardY, cardW, cardH, T.primary);
    
    spr.setTextSize(1);
    spr.setTextColor(T.text);
    
    if (!SPIFFS.exists(_fileName)) {
        spr.drawString("No note.txt found", cardX + 10, cardY + 20);
        spr.setTextColor(T.dim);
        spr.drawString("Upload via Web UI", cardX + 10, cardY + 40);
        return;
    }
    
    fs::File f = SPIFFS.open(_fileName, "r");
    if (!f) {
        spr.drawString("Error opening file", cardX + 10, cardY + 20);
        return;
    }
    
    // We can fit about 11 lines of text, 20 chars per line (6x8 font, so 120 pixels wide -> 20 chars max)
    const uint8_t maxLines = 12;
    const uint8_t charsPerLine = 20;
    const uint16_t charsPerPage = maxLines * charsPerLine; // very rough
    
    // Advance to offset
    uint16_t linesToSkip = _offset * maxLines;
    uint16_t linesRead = 0;
    String currentLine = "";
    
    // Skip lines
    while (f.available() && linesRead < linesToSkip) {
        char c = f.read();
        if (c == '\n' || currentLine.length() >= charsPerLine - 1) {
            linesRead++;
            currentLine = "";
        } else {
            currentLine += c;
        }
    }
    
    // If we skipped past EOF, revert offset
    if (!f.available() && linesRead < linesToSkip && _offset > 0) {
        _offset--;
        f.close();
        return; // will re-render next frame
    }
    
    // Read and print page
    uint8_t drawnLines = 0;
    currentLine = "";
    int16_t y = cardY + 4;
    
    while (f.available() && drawnLines < maxLines) {
        char c = f.read();
        if (c == '\n' || currentLine.length() >= charsPerLine - 1) {
            if(c != '\n' && c != '\r') currentLine += c; // append last char if wrapping
            spr.drawString(currentLine, cardX + 4, y);
            y += 10;
            drawnLines++;
            currentLine = "";
        } else if (c != '\r') {
            currentLine += c;
        }
    }
    
    if (currentLine.length() > 0 && drawnLines < maxLines) {
        spr.drawString(currentLine, cardX + 4, y);
    }
    
    f.close();
}
