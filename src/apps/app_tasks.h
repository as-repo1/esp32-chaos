#pragma once
#include "../display/app_base.h"
class AppTasks : public AppBase {
public:
    void onEnter() override;
    void onButtonLeft(bool isDouble) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSPI& tft) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    const char* getTitle()     override { return "Tasks"; }
    const char* getIconChar()  override { return "T"; }
    const char* getOledHint()  override { return "< nav  > toggle"; }
private:
    int8_t _sel = 0;
    void _save();
};
