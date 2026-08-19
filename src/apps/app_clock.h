#pragma once
#include "../display/app_base.h"
class AppClock : public AppBase {
public:
    void renderTFT(TFT_eSPI& tft) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    void onButtonLeft(bool isDouble) override;
    const char* getTitle() override    { return "Clock"; }
    const char* getIconChar() override { return "C"; }
private:
    uint8_t _face = 0; // 0=digital, 1=retro LCD
};
