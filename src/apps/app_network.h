#pragma once
#include "../display/app_base.h"
class AppNetwork : public AppBase {
public:
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle()     override { return "Network"; }
    const char* getIconChar()  override { return "N"; }
};
