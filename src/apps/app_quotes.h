#pragma once
#include "../display/app_base.h"
class AppQuotes : public AppBase {
    uint8_t _idx = 0;
    uint32_t _lastAuto = 0;
public:
    void onEnter() override;
    void onButtonRight(bool l) override;
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "Quotes"; }
    const char* getIconChar()  override { return "Q"; }
    const char* getOledHint()  override { return "> next quote"; }
};
