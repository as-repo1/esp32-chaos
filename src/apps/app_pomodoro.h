#pragma once
#include "../display/app_base.h"
class AppPomodoro : public AppBase {
public:
    void onEnter() override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSPI& tft) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    const char* getTitle()     override { return "Pomo"; }
    const char* getIconChar()  override { return "P"; }
    const char* getOledHint()  override { return "> start/pause  hold=rst"; }

    // Accessible from HomeScreen widget
    bool isRunning() const { return _running; }
    uint32_t remaining() const { return _remaining; }

private:
    enum Phase : uint8_t { WORK, BREAK };
    Phase    _phase     = WORK;
    bool     _running   = false;
    uint32_t _remaining = 0;  // ms
    uint32_t _lastTick  = 0;
    uint8_t  _session   = 0;
    void _reset();
    void _update();
};
