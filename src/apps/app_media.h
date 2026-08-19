#pragma once
#include "../display/app_base.h"
class AppMedia : public AppBase {
public:
    void onButtonLeft(bool d) override;
    void onButtonRight(bool l) override;
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "Media"; }
    const char* getIconChar()  override { return "M"; }
    const char* getOledHint()  override { return "< prev/next  > play"; }
};
