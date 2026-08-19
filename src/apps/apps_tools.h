#pragma once
#include "app_base.h"

// ── AppDocker ────────────────────────────────────────────────────────────────
class AppDocker : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Docker"; }
    const char* getIconChar() override { return "D"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Remote Containers Monitor"; }
    const char* getOledHint() override { return "< nav  > restart"; }
};

// ── AppMedia ─────────────────────────────────────────────────────────────────
class AppMedia : public AppBase {
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Media"; }
    const char* getIconChar() override { return "M"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Bluetooth Media Remote"; }
    const char* getOledHint() override { return "< prev  > play  hold< nxt  hold> vol+"; }
};

// ── AppMacros ────────────────────────────────────────────────────────────────
class AppMacros : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Macros"; }
    const char* getIconChar() override { return "K"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "6 Quick-Action Remote Keys"; }
    const char* getOledHint() override { return "< select  > trigger"; }
};

// ── AppQuotes ────────────────────────────────────────────────────────────────
class AppQuotes : public AppBase {
    uint8_t  _idx = 0;
    uint32_t _lastCycle = 0;
public:
    void onEnter() override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Quotes"; }
    const char* getIconChar() override { return "Q"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Stoic & Daily Wisdom"; }
    const char* getOledHint() override { return "> next quote"; }
};
