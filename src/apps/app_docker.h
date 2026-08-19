#pragma once
#include "../display/app_base.h"
class AppDocker : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool d) override;
    void onButtonRight(bool l) override;
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "Docker"; }
    const char* getIconChar()  override { return "D"; }
    const char* getOledHint()  override { return "< nav  > restart"; }
};
