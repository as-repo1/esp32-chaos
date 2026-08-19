#pragma once
#include "../display/app_base.h"
class AppSysstat : public AppBase {
public:
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "System"; }
    const char* getIconChar()  override { return "S"; }
};
