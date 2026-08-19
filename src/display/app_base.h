#pragma once
#include <TFT_eSPI.h>
#include <Adafruit_SSD1306.h>
#include "../../include/config.h"

// Abstract base class for all NanoDeck apps
class AppBase {
public:
    virtual ~AppBase() = default;
    virtual void onEnter() {}
    virtual void onExit()  {}
    virtual void onButtonLeft(bool isDouble)  {}   // false=single, true=double
    virtual void onButtonRight(bool isLong)   {}   // false=single, true=long (handled by nav manager)
    virtual void renderTFT(TFT_eSPI& tft)    = 0;
    virtual void renderOLED(Adafruit_SSD1306& oled) {}
    virtual const char* getTitle()           = 0;
    virtual const char* getOledHint()        { return "< fwd  action >"; }
    virtual const char* getIconChar()        { return "?"; }  // single char or emoji shorthand
};
