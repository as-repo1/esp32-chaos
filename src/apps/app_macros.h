#pragma once
#include "../display/app_base.h"
class AppMacros : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool d) override;
    void onButtonRight(bool l) override;
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "Macros"; }
    const char* getIconChar()  override { return "K"; }
    const char* getOledHint()  override { return "< select  > fire!"; }
};
