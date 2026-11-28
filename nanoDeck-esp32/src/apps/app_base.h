#pragma once
#include <TFT_eSPI.h>
#include <Adafruit_SSD1306.h>
#include "../../include/config.h"

class AppBase {
public:
    virtual ~AppBase() = default;
    virtual void onEnter() {}
    virtual void onExit()  {}
    virtual void onButtonLeft(bool isHold) {}
    virtual void onButtonRight(bool isLong) {}
    virtual void renderTFT(TFT_eSprite& sprite) = 0;
    virtual void renderOLED(Adafruit_SSD1306& oled) {}
    virtual const char* getTitle() = 0;
    virtual const char* getIconChar() { return "?"; }
    virtual const char* getCategory() { return "App"; }
    virtual const char* getDesc() { return "NanoDeck Application"; }
    virtual const char* getOledHint() { return "< fwd  hold< back  > act"; }
};
