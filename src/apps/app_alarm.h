#pragma once
#include "../display/app_base.h"
class AppAlarm : public AppBase {
    uint8_t _editField = 0; // 0=hour, 1=minute, 2=enabled
public:
    void onButtonLeft(bool d) override;
    void onButtonRight(bool l) override;
    void renderTFT(TFT_eSPI& tft) override;
    // Call from sensor/main task each minute to check alarm
    static void check();
    const char* getTitle()     override { return "Alarm"; }
    const char* getIconChar()  override { return "A"; }
    const char* getOledHint()  override { return "< field  > change"; }
};
