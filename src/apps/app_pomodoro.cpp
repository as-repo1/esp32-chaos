#include "app_pomodoro.h"
#include "../display/tft_engine.h"
#include "../ui/toast.h"
#include "../../include/config.h"

void AppPomodoro::_reset() {
    _running  = false;
    _phase    = WORK;
    _remaining = (uint32_t)g_cfg.pomWorkMin * 60000UL;
}

void AppPomodoro::_update() {
    if (!_running) return;
    uint32_t now = millis();
    uint32_t dt  = now - _lastTick;
    _lastTick = now;
    if (_remaining <= dt) {
        _remaining = 0;
        _running = false;
        if (_phase == WORK) {
            _session++;
            _phase = BREAK;
            _remaining = (uint32_t)g_cfg.pomBreakMin * 60000UL;
            Toast::show("Work done! Break time!");
        } else {
            _phase = WORK;
            _remaining = (uint32_t)g_cfg.pomWorkMin * 60000UL;
            Toast::show("Break over! Focus!");
        }
        _running = true;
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
        Toast::show("Timer reset");
        return;
    }
    _running = !_running;
    _lastTick = millis();
    Toast::show(_running ? "Timer started!" : "Paused");
}

void AppPomodoro::renderTFT(TFT_eSPI& tft) {
    _update();
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader(_phase == WORK ? "Pomodoro - Work" : "Pomodoro - Break");

    // ── Ring / arc progress bar ───────────────────────────────────────────────
    uint32_t total = (uint32_t)(_phase == WORK ? g_cfg.pomWorkMin : g_cfg.pomBreakMin) * 60000UL;
    float pct = total > 0 ? (float)_remaining / total : 0.0f;

    // Background arc
    int16_t cx = TFT_W / 2, cy = 80, r = 36;
    tft.fillCircle(cx, cy, r, T.surface);
    tft.drawCircle(cx, cy, r, T.dim);

    // Filled arc (approximate with segments)
    float angle = pct * 360.0f;
    uint16_t col = _phase == WORK ? T.primary : T.secondary;
    for (int16_t deg = 0; deg < (int16_t)angle; deg += 3) {
        float rad = (deg - 90) * M_PI / 180.0f;
        int16_t px = cx + (int16_t)(r * cos(rad));
        int16_t py = cy + (int16_t)(r * sin(rad));
        tft.fillCircle(px, py, 3, col);
    }

    // Inner circle (mask)
    tft.fillCircle(cx, cy, r - 7, T.bg);

    // Countdown text
    uint32_t secs  = _remaining / 1000;
    uint32_t mins  = secs / 60;
    secs %= 60;
    char buf[8];
    snprintf(buf, sizeof buf, "%02d:%02d", (int)mins, (int)secs);
    tft.setTextSize(2);
    tft.setTextColor(_running ? T.primary : T.dim);
    tft.drawString(buf, cx - 24, cy - 8);

    // Status
    tft.setTextSize(1);
    tft.setTextColor(T.dim);
    tft.drawString(_running ? "Running" : "Paused", cx - 18, cy + 14);

    // Session count
    tft.setTextColor(T.secondary);
    char sess[16];
    snprintf(sess, sizeof sess, "Sessions: %d", _session);
    tft.drawString(sess, (TFT_W - strlen(sess) * 6) / 2, 128);

    // Progress bar
    TftEngine::drawProgressBar(10, 138, TFT_W - 20, 8, pct, col);

    // Hints
    tft.setTextColor(T.dim);
    tft.drawString("> toggle  hold=reset", 2, TFT_H - 10);
}

void AppPomodoro::renderOLED(Adafruit_SSD1306& oled) {
    _update();
    uint32_t secs = _remaining / 1000;
    uint32_t mins = secs / 60; secs %= 60;
    oled.setCursor(0, 42);
    oled.setTextSize(1);
    char buf[32];
    snprintf(buf, sizeof buf, "%s %02d:%02d %s",
             _phase == WORK ? "Work" : "Break", (int)mins, (int)secs,
             _running ? "" : "(paused)");
    oled.print(buf);
}
