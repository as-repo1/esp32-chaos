#pragma once
#include "app_base.h"
#include "../sensors/sensor_manager.h"

// ── AppClock ─────────────────────────────────────────────────────────────────
class AppClock : public AppBase {
    uint8_t _face = 0; // 0=Modern, 1=Analog, 2=Aviator, 3=Radial, 4=Terminal, 5=Dashboard, 6=Matrix, 7=Word, 8=F-91 LCD, 9=Royale AE-1200, 10=Square 5600, 11=Databank, 12=Diver 200M
    static constexpr uint8_t FACE_COUNT = 13;
    int _lastSec = -1;
    uint32_t _lastSecChangeMs = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Clock"; }
    const char* getIconChar() override { return "C"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "13 Watchfaces & Smooth Seconds"; }
    const char* getOledHint() override { return "< prev face  > next face"; }
};

// ── AppWeather ───────────────────────────────────────────────────────────────
class AppWeather : public AppBase {
    uint8_t _theme = 0; // 0=Dashboard, 1=Sky Scene, 2=Analog Dial, 3=Retro Terminal, 4=Modern Minimal
    static constexpr uint8_t THEME_COUNT = 5;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Weather"; }
    const char* getIconChar() override { return "W"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "5 Weather Themes & Zambretti"; }
    const char* getOledHint() override { return "< prev theme  > next theme"; }
};

// ── AppGraph ─────────────────────────────────────────────────────────────────
class AppGraph : public AppBase {
    enum Mode : uint8_t { ALL, TEMP, HUMID, PRESS } _mode = ALL;
    WeatherSample _samples[WLOG_MAX_SAMPLES];
    uint16_t      _sampleCount = 0;
    bool _fullScreen = false;
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Graph"; }
    const char* getIconChar() override { return "G"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "48h Environmental History"; }
    const char* getOledHint() override { return "< mode  > cycle"; }
};

// ── AppNetwork ───────────────────────────────────────────────────────────────
class AppNetwork : public AppBase {
    uint8_t _page = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Network"; }
    const char* getIconChar() override { return "N"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "WiFi, Web UI & GitHub"; }
    const char* getOledHint() override { return "< prev page  > next page"; }
};

// ── AppSysstat ───────────────────────────────────────────────────────────────
class AppSysstat : public AppBase {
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
};

// ── AppSettings ─────────────────────────────────────────────────────────────
class AppSettings : public AppBase {
    int8_t _mode   = 0; // 0=Main Settings, 1=Menu Apps Visibility Editor
    int8_t _sel    = 0; // 0=Theme, 1=Brightness, 2=Local Srv, 3=Menu Apps, 4=Info
    int8_t _appSel = 0; // 0..12 (13 apps)
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Settings"; }
    const char* getIconChar() override { return "⚙"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "Theme, Apps & Server"; }
};
