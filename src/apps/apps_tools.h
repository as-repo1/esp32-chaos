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
    const char* getOledHint() override { return "< nav  > restart"; }
};

// ── AppMedia ─────────────────────────────────────────────────────────────────
class AppMedia : public AppBase {
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Media"; }
    const char* getIconChar() override { return "M"; }
    const char* getOledHint() override { return "< prev  hold< next  > play"; }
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
    const char* getOledHint() override { return "> next quote"; }
};
