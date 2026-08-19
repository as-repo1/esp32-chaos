#pragma once
#include "app_base.h"

// ── AppDocker ────────────────────────────────────────────────────────────────
class AppDocker : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Docker"; }
    const char* getIconChar() override { return "D"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Remote Containers Monitor"; }
    const char* getOledHint() override { return "< nav  > restart"; }
};

// ── AppMedia ─────────────────────────────────────────────────────────────────
class AppMedia : public AppBase {
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Media"; }
    const char* getIconChar() override { return "M"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Bluetooth Media Remote"; }
    const char* getOledHint() override { return "< prev  > play  hold< nxt  hold> vol+"; }
};

// ── AppVisualizer ────────────────────────────────────────────────────────────
class AppVisualizer : public AppBase {
public:
    enum Mode : uint8_t { SPECTRUM_BARS, OSCILLOSCOPE, LISSAJOUS, MATRIX_WATERFALL, MODE_COUNT };
private:
    Mode    _mode = SPECTRUM_BARS;
    float   _phase = 0.0f;
    float   _peaks[16] = {0};
    uint8_t _speed = 1; // 1=Normal, 2=Fast, 0=Slow
    bool    _freeze = false;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Visualizer"; }
    const char* getIconChar() override { return "V"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Audio Spectrum & Waveform Scope"; }
    const char* getOledHint() override { return "< mode  > speed/pause"; }
};

// ── AppMacros ────────────────────────────────────────────────────────────────
class AppMacros : public AppBase {
    int8_t _sel = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Macros"; }
    const char* getIconChar() override { return "K"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "6 Quick-Action Remote Keys"; }
    const char* getOledHint() override { return "< select  > trigger"; }
};

// ── AppQuotes ────────────────────────────────────────────────────────────────
class AppQuotes : public AppBase {
    uint8_t  _idx = 0;
    uint32_t _lastCycle = 0;
public:
    void onEnter() override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Quotes"; }
    const char* getIconChar() override { return "Q"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Stoic & Daily Wisdom"; }
    const char* getOledHint() override { return "> next quote"; }
};

// ── AppGPIO ──────────────────────────────────────────────────────────────────
class AppGPIO : public AppBase {
public:
    enum Mode : uint8_t { ANALOG_PINS, DIGITAL_BUS, ADC_OSCILLOSCOPE, PINOUT_MAP, MODE_COUNT };
private:
    Mode    _mode = ANALOG_PINS;
    uint8_t _adcPinIdx = 0; // 0=GPIO34, 1=GPIO35, 2=GPIO36(VP), 3=GPIO39(VN)
    float   _adcHistory[64] = {0};
    uint8_t _histIdx = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "GPIO Analyzer"; }
    const char* getIconChar() override { return "G"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Live Logic & ADC Voltmeter"; }
    const char* getOledHint() override { return "< mode  > probe pin"; }
};


