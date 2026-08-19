#include "apps_system.h"
#include "../display/display_manager.h"
#include "../storage/storage_manager.h"
#include <WiFi.h>
#include <time.h>
#include <cmath>

// ══════════════════════════════════════════════════════════════════════════════
// AppClock
// ══════════════════════════════════════════════════════════════════════════════
void AppClock::onButtonRight(bool isLong) {
    _face = (_face + 1) % 2;
}

void AppClock::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Clock");

    struct tm ti;
    if (!getLocalTime(&ti)) {
        spr.setTextSize(2);
        spr.setTextColor(T.dim);
        spr.drawString("NTP Sync...", 16, 60);
        return;
    }

    if (_face == 0) {
        // Digital Face
        char timeBuf[10];
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
        spr.setTextSize(3);
        spr.setTextColor(T.primary);
        spr.drawString(timeBuf, (TFT_W - 5 * 18) / 2, 36);

        char secBuf[6];
        snprintf(secBuf, sizeof(secBuf), ":%02d", ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString(secBuf, (TFT_W - 5 * 18) / 2 + 5 * 18 + 2, 42);

        // Seconds Progress Bar
        DisplayManager::drawProgressBar(8, 72, TFT_W - 16, 6, ti.tm_sec / 59.0f, T.primary);

        // Full Date
        char dateBuf[24];
        const char* days[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
        snprintf(dateBuf, sizeof(dateBuf), "%s", days[ti.tm_wday]);
        spr.setTextSize(1);
        spr.setTextColor(T.text);
        spr.drawString(dateBuf, (TFT_W - strlen(dateBuf) * 6) / 2, 90);

        char dmy[20];
        snprintf(dmy, sizeof(dmy), "%02d / %02d / %04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        spr.setTextColor(T.dim);
        spr.drawString(dmy, (TFT_W - strlen(dmy) * 6) / 2, 104);
    } else {
        // Retro LCD Face
        spr.fillRoundRect(8, 30, TFT_W - 16, 50, 4, T.surface);
        spr.drawRoundRect(8, 30, TFT_W - 16, 50, 4, T.secondary);

        char buf[12];
        snprintf(buf, sizeof(buf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.primary);
        spr.drawString(buf, 16, 46);

        char dateBuf[20];
        snprintf(dateBuf, sizeof(dateBuf), "DATE: %02d.%02d.%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString(dateBuf, 16, 92);
    }

    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("> toggle face", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppWeather
// ══════════════════════════════════════════════════════════════════════════════
void AppWeather::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Weather");

    // Temperature (Big)
    char tbuf[16];
    snprintf(tbuf, sizeof(tbuf), "%.1f", g_sensor.temperature);
    spr.setTextSize(3);
    spr.setTextColor(T.primary);
    spr.drawString(tbuf, 10, 24);

    spr.setTextSize(2);
    spr.setTextColor(T.secondary);
    spr.drawString("C", 10 + strlen(tbuf) * 18 + 2, 28);

    // Humidity Card
    DisplayManager::drawCard(4, 58, TFT_W - 8, 34, "Humidity");
    char hbuf[16];
    snprintf(hbuf, sizeof(hbuf), "%.0f%%", g_sensor.humidity);
    spr.setTextColor(T.text);
    spr.setTextSize(1);
    spr.drawString(hbuf, 12, 74);
    DisplayManager::drawProgressBar(48, 74, TFT_W - 58, 8, g_sensor.humidity / 100.0f, T.secondary);

    // Pressure & Trend Card
    DisplayManager::drawCard(4, 96, TFT_W - 8, 34, "Barometer");
    char pbuf[32];
    const char* trendStr = (g_sensor.trend > 0) ? "Rising" : (g_sensor.trend < 0) ? "Falling" : "Steady";
    snprintf(pbuf, sizeof(pbuf), "%.0f hPa  %s", g_sensor.pressure, trendStr);
    spr.setTextColor(T.text);
    spr.setTextSize(1);
    spr.drawString(pbuf, 12, 112);

    // Zambretti Forecast Badge
    const char* fc = SensorManager::getForecastLabel(g_sensor.zambretti);
    spr.fillRoundRect(4, 134, TFT_W - 8, 20, 3, T.surface);
    spr.drawRoundRect(4, 134, TFT_W - 8, 20, 3, T.primary);
    DisplayManager::drawScrollingText(fc, 8, 140, TFT_W - 16, T.primary, 1);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppGraph
// ══════════════════════════════════════════════════════════════════════════════
void AppGraph::onEnter() {
    _sampleCount = SensorManager::readWeatherLog(_samples, WLOG_MAX_SAMPLES);
}

void AppGraph::onButtonLeft(bool isHold) {
    if (isHold) _mode = (Mode)((_mode - 1 + 4) % 4);
    else        _mode = (Mode)((_mode + 1) % 4);
}

void AppGraph::onButtonRight(bool isLong) {
    onEnter(); // Refresh from SPIFFS
    DisplayManager::showToast("Graph refreshed");
}

void AppGraph::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    const char* titles[] = { "Weather 48h", "Temp 48h", "Humidity 48h", "Pressure 48h" };
    DisplayManager::drawHeader(titles[_mode]);

    if (_sampleCount < 2) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("Logging weather...", 12, 60);
        spr.drawString("Need >= 2 samples", 12, 74);
        return;
    }

    const int16_t gx = 6, gy = 24, gw = TFT_W - 12, gh = 100;
    spr.drawRect(gx, gy, gw, gh, T.dim);

    // Draw grid lines
    for (int y = gy + 25; y < gy + gh; y += 25) {
        spr.drawFastHLine(gx + 1, y, gw - 2, T.surface);
    }

    auto drawLine = [&](float WeatherSample::*field, uint16_t color) {
        float minV = _samples[0].*field, maxV = _samples[0].*field;
        for (uint16_t i = 1; i < _sampleCount; i++) {
            float v = _samples[i].*field;
            if (v < minV) minV = v;
            if (v > maxV) maxV = v;
        }
        if (maxV - minV < 0.01f) maxV += 1.0f;

        int16_t prevPx = -1, prevPy = -1;
        for (uint16_t i = 0; i < _sampleCount; i++) {
            float v = _samples[i].*field;
            int16_t px = gx + (int16_t)((float)i / (_sampleCount - 1) * (gw - 2)) + 1;
            int16_t py = gy + gh - 2 - (int16_t)((v - minV) / (maxV - minV) * (gh - 4));
            if (prevPx >= 0) spr.drawLine(prevPx, prevPy, px, py, color);
            prevPx = px; prevPy = py;
        }
    };

    if (_mode == ALL || _mode == TEMP)   drawLine(&WeatherSample::temp,     RGB565(255, 60,  60));
    if (_mode == ALL || _mode == HUMID)  drawLine(&WeatherSample::humidity, RGB565(60,  180, 255));
    if (_mode == ALL || _mode == PRESS)  drawLine(&WeatherSample::pressure, RGB565(80,  230, 80));

    // Legend
    spr.setTextSize(1);
    spr.setTextColor(RGB565(255, 60, 60));  spr.drawString("T:Red", 4, 130);
    spr.setTextColor(RGB565(60, 180, 255)); spr.drawString("H:Blu", 46, 130);
    spr.setTextColor(RGB565(80, 230, 80));  spr.drawString("P:Grn", 88, 130);

    spr.setTextColor(T.dim);
    spr.drawString("< mode  > reload", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppNetwork
// ══════════════════════════════════════════════════════════════════════════════
void AppNetwork::onButtonRight(bool isLong) {
    g_cfg.serverEnabled = !g_cfg.serverEnabled;
    StorageManager::saveConfig(g_cfg);
    if (g_cfg.serverEnabled) {
        char msg[48];
        snprintf(msg, sizeof(msg), "Server ON: %s", g_cfg.serverIP);
        DisplayManager::showToast(msg, 3000);
    } else {
        DisplayManager::showToast("Server: OFF (Disabled)", 3000);
    }
}

void AppNetwork::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Network");

    spr.setTextColor(T.primary);
    spr.setTextSize(1);
    spr.drawString(WiFi.status() == WL_CONNECTED ? "Connected" : "Offline", 6, 24);

    spr.setTextColor(T.text);
    char ip[32];
    snprintf(ip, sizeof(ip), "IP: %s", WiFi.localIP().toString().c_str());
    spr.drawString(ip, 6, 38);

    int32_t rssi = WiFi.RSSI();
    char rssiStr[24];
    snprintf(rssiStr, sizeof(rssiStr), "RSSI: %d dBm", (int)rssi);
    spr.setTextColor(T.secondary);
    spr.drawString(rssiStr, 6, 52);
    float rssiPct = constrain((rssi + 100) / 50.0f, 0.0f, 1.0f);
    DisplayManager::drawProgressBar(6, 64, TFT_W - 12, 6, rssiPct, T.secondary);

    spr.drawFastHLine(6, 78, TFT_W - 12, T.dim);

    spr.setTextColor(T.text);
    char pbuf[32];
    if (g_net.pingLocal >= 0) snprintf(pbuf, sizeof(pbuf), "Local: %d ms", (int)g_net.pingLocal);
    else                      snprintf(pbuf, sizeof(pbuf), "Local: timeout");
    spr.drawString(pbuf, 6, 86);

    if (g_net.pingNet >= 0)   snprintf(pbuf, sizeof(pbuf), "Internet: %d ms", (int)g_net.pingNet);
    else                      snprintf(pbuf, sizeof(pbuf), "Internet: timeout");
    spr.drawString(pbuf, 6, 100);

    char mac[32];
    snprintf(mac, sizeof(mac), "MAC: %s", WiFi.macAddress().c_str());
    spr.setTextColor(T.dim);
    spr.drawString(mac, 6, 118);

    char srv[64];
    if (g_cfg.serverEnabled) {
        snprintf(srv, sizeof(srv), "Srv: [ON] %s:%d", g_cfg.serverIP, g_cfg.serverPort);
        spr.setTextColor(T.secondary);
    } else {
        snprintf(srv, sizeof(srv), "Srv: [OFF] Disabled");
        spr.setTextColor(T.dim);
    }
    spr.drawString(srv, 6, 132);

    spr.setTextColor(T.dim);
    spr.drawString("> toggle server", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppSysstat
// ══════════════════════════════════════════════════════════════════════════════
void AppSysstat::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("System Stats");

    if (!g_sysstat.available) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("Server unreachable", 6, 50);
        char srv[32];
        snprintf(srv, sizeof(srv), "%s:%d", g_cfg.serverIP, g_cfg.serverPort);
        spr.drawString(srv, 6, 66);
        return;
    }

    auto drawStat = [&](const char* lbl, float pct, uint16_t col, int16_t y) {
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString(lbl, 6, y);
        char val[8];
        snprintf(val, sizeof(val), "%.0f%%", pct);
        spr.setTextColor(col);
        spr.drawString(val, TFT_W - strlen(val) * 6 - 6, y);
        DisplayManager::drawProgressBar(6, y + 10, TFT_W - 12, 7, pct / 100.0f, col);
    };

    drawStat("CPU",  g_sysstat.cpuPercent,  T.primary,   24);
    drawStat("RAM",  g_sysstat.ramPercent,  T.secondary, 48);
    drawStat("Disk", g_sysstat.diskPercent, T.accent,    72);

    spr.drawFastHLine(6, 96, TFT_W - 12, T.dim);

    spr.setTextColor(T.secondary);
    spr.setTextSize(1);
    char netbuf[32];
    snprintf(netbuf, sizeof(netbuf), "Rx: %.0f kb/s", g_sysstat.netRxKbps);
    spr.drawString(netbuf, 6, 104);
    snprintf(netbuf, sizeof(netbuf), "Tx: %.0f kb/s", g_sysstat.netTxKbps);
    spr.drawString(netbuf, 6, 118);

    spr.setTextColor(T.dim);
    char heap[24];
    snprintf(heap, sizeof(heap), "ESP Free: %d kB", (int)(ESP.getFreeHeap() / 1024));
    spr.drawString(heap, 6, 136);
}
