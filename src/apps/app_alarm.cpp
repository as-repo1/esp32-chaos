#include "app_alarm.h"
#include "../display/tft_engine.h"
#include "../storage/config_store.h"
#include "../ui/toast.h"
#include "../../include/config.h"
#include <time.h>

void AppAlarm::onButtonLeft(bool d) {
    _editField = (_editField + 1) % 3;
}

void AppAlarm::onButtonRight(bool l) {
    if (_editField == 0) g_cfg.alarm.hour   = (g_cfg.alarm.hour   + 1) % 24;
    if (_editField == 1) g_cfg.alarm.minute = (g_cfg.alarm.minute + 5) % 60;
    if (_editField == 2) g_cfg.alarm.enabled = !g_cfg.alarm.enabled;
    ConfigStore::save(g_cfg);
}

void AppAlarm::check() {
    if (!g_cfg.alarm.enabled) return;
    struct tm ti;
    if (!getLocalTime(&ti)) return;
    if (ti.tm_hour == g_cfg.alarm.hour && ti.tm_min == g_cfg.alarm.minute && ti.tm_sec < 5) {
        Toast::show("!!! ALARM !!!", 5000);
        // Visual flash handled by render each frame
    }
}

void AppAlarm::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();
    TftEngine::drawHeader("Alarm");

    // Alarm time (big)
    tft.setTextSize(3);
    char buf[6];
    snprintf(buf, sizeof buf, "%02d:%02d", g_cfg.alarm.hour, g_cfg.alarm.minute);

    // Highlight selected field
    if (_editField == 0) tft.setTextColor(T.primary);
    else tft.setTextColor(T.text);
    char hh[3]; snprintf(hh, 3, "%02d", g_cfg.alarm.hour);
    tft.drawString(hh, 20, 38);

    tft.setTextColor(T.dim);
    tft.drawString(":", 56, 38);

    if (_editField == 1) tft.setTextColor(T.primary);
    else tft.setTextColor(T.text);
    char mm[3]; snprintf(mm, 3, "%02d", g_cfg.alarm.minute);
    tft.drawString(mm, 68, 38);

    // Enabled toggle
    tft.setTextSize(1);
    if (_editField == 2) tft.setTextColor(T.primary);
    else tft.setTextColor(T.dim);
    tft.drawString("Enabled:", 10, 86);
    tft.setTextColor(g_cfg.alarm.enabled ? T.secondary : T.dim);
    tft.drawString(g_cfg.alarm.enabled ? "ON" : "OFF", 70, 86);

    // Current time
    struct tm ti;
    if (getLocalTime(&ti)) {
        tft.setTextColor(T.dim);
        char cur[16];
        snprintf(cur, sizeof cur, "Now: %02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        tft.drawString(cur, 4, 108);
    }

    tft.setTextColor(T.dim);
    tft.drawString("< field  > value", 4, TFT_H - 10);
}
