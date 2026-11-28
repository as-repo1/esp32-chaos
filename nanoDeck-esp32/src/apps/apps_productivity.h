#pragma once
#include "app_base.h"

// ── AppPomodoro ──────────────────────────────────────────────────────────────
class AppPomodoro : public AppBase {
    enum Phase : uint8_t { WORK, BREAK } _phase = WORK;
    bool     _running   = false;
    uint32_t _remaining = 0;
    uint32_t _lastTick  = 0;
    uint8_t  _session   = 0;
    void _reset();
    void _update();
public:
    void onEnter() override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    const char* getTitle() override { return "Pomo"; }
    const char* getIconChar() override { return "P"; }
    const char* getCategory() override { return "Productivity"; }
    const char* getDesc() override { return "Focus & Break Interval Timer"; }
    const char* getOledHint() override { return "> play/pause  hold> rst"; }
    // Read-only getters used by OLED_MODE_POMODORO
    uint32_t getRemaining()  const { return _remaining; }
    bool     isRunning()     const { return _running; }
    bool     isWorkPhase()   const { return _phase == WORK; }
    uint8_t  getSession()    const { return _session; }
};

// ── AppTasks ─────────────────────────────────────────────────────────────────
class AppTasks : public AppBase {
    int8_t _sel = 0;
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Tasks"; }
    const char* getIconChar() override { return "T"; }
    const char* getCategory() override { return "Productivity"; }
    const char* getDesc() override { return "Todo Checklist on SPIFFS"; }
    const char* getOledHint() override { return "< nav  > toggle"; }
};

// ── AppAlarm ─────────────────────────────────────────────────────────────────
class AppAlarm : public AppBase {
    uint8_t _field = 0; // 0=hour, 1=minute, 2=enable
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    static void checkAlarm();
    const char* getTitle() override { return "Alarm"; }
    const char* getIconChar() override { return "A"; }
    const char* getCategory() override { return "Productivity"; }
    const char* getDesc() override { return "Daily Audio/Visual Alarm"; }
    const char* getOledHint() override { return "< field  > change"; }
};

// ── AppReader (E-Reader / Notepad) ───────────────────────────────────────────
class AppReader : public AppBase {
    String _fileName;
    uint32_t _offset = 0;
    bool _loaded = false;
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Reader"; }
    const char* getIconChar() override { return "R"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Read Text Files"; }
    const char* getOledHint() override { return "< prev page  > next page"; }
};
