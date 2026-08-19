#pragma once
#include "../display/app_base.h"
class AppWeather : public AppBase {
public:
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle() override    { return "Weather"; }
    const char* getIconChar() override { return "W"; }
};
