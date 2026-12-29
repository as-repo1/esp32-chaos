import sys

# 1. Update AppSysstat renderTFT in apps_system.cpp
with open('src/apps/apps_system.cpp', 'r') as f:
    content = f.read()

sysstat_render_old = '''void AppSysstat::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("System");

    const int16_t cardX = 4, cardY = 24, cardW = TFT_W - 8, cardH = 34;

    // CPU Card'''

sysstat_render_new = '''void AppSysstat::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("System");

    // History tracking (every 2 seconds)
    if (millis() - _lastTick > 2000) {
        _lastTick = millis();
        _cpuHist[_histIdx] = (uint8_t)g_sysstat.cpuPercent;
        _ramHist[_histIdx] = (uint8_t)g_sysstat.ramPercent;
        _histIdx = (_histIdx + 1) % 120;
    }

    if (_page == 1) {
        // Graph view
        spr.drawRect(4, 24, 120, 100, T.border);
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString("CPU", 8, 28);
        spr.setTextColor(T.secondary);
        spr.drawString("RAM", 30, 28);

        // Draw graph (116 points)
        for (int i = 0; i < 115; i++) {
            int histI = (_histIdx + i) % 120;
            int histNext = (_histIdx + i + 1) % 120;
            
            // CPU
            int y1c = 120 - (_cpuHist[histI] * 90 / 100);
            int y2c = 120 - (_cpuHist[histNext] * 90 / 100);
            spr.drawLine(6 + i, y1c, 7 + i, y2c, T.primary);

            // RAM
            int y1r = 120 - (_ramHist[histI] * 90 / 100);
            int y2r = 120 - (_ramHist[histNext] * 90 / 100);
            spr.drawLine(6 + i, y1r, 7 + i, y2r, T.secondary);
        }
        
        // Full screen hint
        spr.setTextColor(T.dim);
        spr.drawString("<- Toggle View", 6, 128);
        return;
    }

    const int16_t cardX = 4, cardY = 24, cardW = TFT_W - 8, cardH = 34;

    // CPU Card'''

if sysstat_render_old in content:
    content = content.replace(sysstat_render_old, sysstat_render_new)
    
# 2. Add magnifying glass icon logic to AppGraph
graph_render_old = '''    if (!_fullScreen) {
        DisplayManager::drawHeader(hdr);
        spr.drawRect(gx - 1, gy - 1, gw + 2, gh + 2, T.border);
    } else {
        gx = 2; gy = 2; gw = TFT_W - 4; gh = TFT_H - 4;
    }'''

graph_render_new = '''    if (!_fullScreen) {
        DisplayManager::drawHeader(hdr);
        spr.drawRect(gx - 1, gy - 1, gw + 2, gh + 2, T.border);
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("[+]", TFT_W - 20, TFT_H - 12);
    } else {
        gx = 2; gy = 2; gw = TFT_W - 4; gh = TFT_H - 4;
    }'''

if graph_render_old in content:
    content = content.replace(graph_render_old, graph_render_new)
    
# 3. Add highlight box to AppSettings
settings_render_old = '''        char buf[32];
        if (i == 0) snprintf(buf, sizeof(buf), "Theme: %s", THEMES[g_cfg.theme].name);
        else if (i == 1) snprintf(buf, sizeof(buf), "Bright: %d", g_cfg.brightness);
        else if (i == 2) snprintf(buf, sizeof(buf), "Server: %s", g_cfg.serverEnabled ? "ON" : "OFF");
        else if (i == 3) snprintf(buf, sizeof(buf), "Menu Apps...");
        else if (i == 4) snprintf(buf, sizeof(buf), "System Info...");

        spr.drawString(buf, 10, y);
        y += 18;
    }'''

settings_render_new = '''        char buf[32];
        if (i == 0) snprintf(buf, sizeof(buf), "Theme: %s", THEMES[g_cfg.theme].name);
        else if (i == 1) snprintf(buf, sizeof(buf), "Bright: %d", g_cfg.brightness);
        else if (i == 2) snprintf(buf, sizeof(buf), "Server: %s", g_cfg.serverEnabled ? "ON" : "OFF");
        else if (i == 3) snprintf(buf, sizeof(buf), "Menu Apps...");
        else if (i == 4) snprintf(buf, sizeof(buf), "System Info...");

        if (i == _sel) {
            spr.fillRect(4, y - 2, TFT_W - 8, 16, T.surface);
            spr.drawRect(4, y - 2, TFT_W - 8, 16, T.border);
        }

        spr.drawString(buf, 10, y);
        y += 18;
    }'''

if settings_render_old in content:
    content = content.replace(settings_render_old, settings_render_new)
    
with open('src/apps/apps_system.cpp', 'w') as f:
    f.write(content)

# 4. Fix OLED Toast in display_manager.cpp
with open('src/display/display_manager.cpp', 'r') as f:
    content = f.read()

oled_render_old = '''    if (millis() < _toastExpires && _toastMsg[0] && !inSettings) {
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
        _oled.print("~~~~~~~~~~~~~~~~~~~~~");'''

oled_render_new = '''    if (millis() < _toastExpires && _toastMsg[0] && !inSettings) {
        _oled.setTextSize(1);
        _oled.setTextWrap(false);
        _oled.setCursor(0, 4);
        _oled.print("[*] NanoDeck Alert");
        _oled.drawFastHLine(0, 16, OLED_WIDTH, SSD1306_WHITE);
        _oled.setTextSize(1);
        _oled.setTextWrap(true);
        _oled.setCursor(0, 24);
        _oled.print(_toastMsg);
        _oled.setTextWrap(false);
        _oled.setCursor(0, 52);
        _oled.print("~~~~~~~~~~~~~~~~~~~~~");'''

if oled_render_old in content:
    content = content.replace(oled_render_old, oled_render_new)

with open('src/display/display_manager.cpp', 'w') as f:
    f.write(content)
