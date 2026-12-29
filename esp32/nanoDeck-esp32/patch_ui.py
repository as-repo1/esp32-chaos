import sys

# 1. Update AppSysstat header
with open('src/apps/apps_system.h', 'r') as f:
    content = f.read()

sysstat_h_old = '''class AppSysstat : public AppBase {
public:
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "System"; }
    const char* getIconChar() override { return "S"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "CPU, RAM & Disk Monitor"; }
};'''
sysstat_h_new = '''class AppSysstat : public AppBase {
    uint8_t _page = 0;
    uint8_t _cpuHist[120] = {0};
    uint8_t _ramHist[120] = {0};
    uint16_t _histIdx = 0;
    uint32_t _lastTick = 0;
public:
    void onButtonLeft(bool isHold) override { _page = (_page + 1) % 2; }
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "System"; }
    const char* getIconChar() override { return "S"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "CPU, RAM & Disk Monitor"; }
};'''
if sysstat_h_old in content:
    content = content.replace(sysstat_h_old, sysstat_h_new)

graph_h_old = '''class AppGraph : public AppBase {
    enum Mode : uint8_t { ALL, TEMP, HUMID, PRESS } _mode = ALL;
    WeatherSample _samples[WLOG_MAX_SAMPLES];
    uint16_t      _sampleCount = 0;
public:'''
graph_h_new = '''class AppGraph : public AppBase {
    enum Mode : uint8_t { ALL, TEMP, HUMID, PRESS } _mode = ALL;
    WeatherSample _samples[WLOG_MAX_SAMPLES];
    uint16_t      _sampleCount = 0;
    bool _fullScreen = false;
public:'''
if graph_h_old in content:
    content = content.replace(graph_h_old, graph_h_new)

with open('src/apps/apps_system.h', 'w') as f:
    f.write(content)


# 2. Update apps_system.cpp AppGraph full-screen logic
with open('src/apps/apps_system.cpp', 'r') as f:
    content = f.read()

graph_btn_old = '''void AppGraph::onButtonRight(bool isLong) {
    if (isLong) return; // let OS handle exit
    _mode = (Mode)((_mode + 1) % 4);
}'''
graph_btn_new = '''void AppGraph::onButtonRight(bool isLong) {
    if (isLong) { _fullScreen = !_fullScreen; return; }
    _mode = (Mode)((_mode + 1) % 4);
}'''
if graph_btn_old in content:
    content = content.replace(graph_btn_old, graph_btn_new)

graph_render_old = '''    DisplayManager::drawHeader(hdr);

    // Grid bounding box
    const int16_t gx = 6, gy = 24, gw = 116, gh = 90;
    spr.drawRect(gx - 1, gy - 1, gw + 2, gh + 2, T.border);'''
graph_render_new = '''    
    int16_t gx = 6, gy = 24, gw = 116, gh = 90;
    
    if (!_fullScreen) {
        DisplayManager::drawHeader(hdr);
        spr.drawRect(gx - 1, gy - 1, gw + 2, gh + 2, T.border);
    } else {
        gx = 2; gy = 2; gw = TFT_W - 4; gh = TFT_H - 4;
    }
'''
if graph_render_old in content:
    content = content.replace(graph_render_old, graph_render_new)

# 3. Fix AppSettings text overlap (y spacing)
settings_render_old = '''        char buf[32];
        if (i == 0) snprintf(buf, sizeof(buf), "Theme: %s", THEMES[g_cfg.theme].name);
        else if (i == 1) snprintf(buf, sizeof(buf), "Bright: %d", g_cfg.brightness);
        else if (i == 2) snprintf(buf, sizeof(buf), "Server: %s", g_cfg.serverEnabled ? "ON" : "OFF");
        else if (i == 3) snprintf(buf, sizeof(buf), "Menu Apps...");
        else if (i == 4) snprintf(buf, sizeof(buf), "System Info...");

        spr.drawString(buf, 10, y);
        y += 14;
    }
'''
settings_render_new = '''        char buf[32];
        if (i == 0) snprintf(buf, sizeof(buf), "Theme: %s", THEMES[g_cfg.theme].name);
        else if (i == 1) snprintf(buf, sizeof(buf), "Bright: %d", g_cfg.brightness);
        else if (i == 2) snprintf(buf, sizeof(buf), "Server: %s", g_cfg.serverEnabled ? "ON" : "OFF");
        else if (i == 3) snprintf(buf, sizeof(buf), "Menu Apps...");
        else if (i == 4) snprintf(buf, sizeof(buf), "System Info...");

        spr.drawString(buf, 10, y);
        y += 18;
    }
'''
if settings_render_old in content:
    content = content.replace(settings_render_old, settings_render_new)

settings_list_old = '''    const int16_t maxDisp = 5;
    int16_t startIdx = max(0, _sel - 2);
    int16_t endIdx = min(5, startIdx + maxDisp);
    
    int16_t y = 30;
'''
settings_list_new = '''    const int16_t maxDisp = 4;
    int16_t startIdx = max(0, _sel - 2);
    if(startIdx > 5 - maxDisp) startIdx = 5 - maxDisp;
    if(startIdx < 0) startIdx = 0;
    int16_t endIdx = min(5, startIdx + maxDisp);
    
    int16_t y = 30;
'''
if settings_list_old in content:
    content = content.replace(settings_list_old, settings_list_new)

with open('src/apps/apps_system.cpp', 'w') as f:
    f.write(content)
