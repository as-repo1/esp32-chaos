#pragma once
#include "../display/app_base.h"
#include "../storage/weather_log.h"
class AppGraph : public AppBase {
public:
    void onEnter() override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSPI& tft) override;
    const char* getTitle() override    { return "Graph"; }
    const char* getIconChar() override { return "G"; }
    const char* getOledHint() override { return "> cycle metric"; }
private:
    uint8_t _mode = 0; // 0=all, 1=temp, 2=humid, 3=pressure
    static const uint8_t MAX_SAMPLES = 60;
    WeatherSample _samples[MAX_SAMPLES];
    uint16_t _sampleCount = 0;
};
