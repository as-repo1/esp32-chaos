#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Adafruit_SSD1306.h>
#include "../../include/config.h"
#include "../apps/app_base.h"

enum class NavState : uint8_t {
    HOME, DRAWER, IN_APP, QUICK_SETTINGS, ABOUT_MANUAL
};

namespace DisplayManager {
    void begin();
    void setBrightness(uint8_t val);
    void showBoot();
    void showToast(const char* msg, uint32_t durMs = 2500);
    void handleActivity();

    // Frame rendering
    TFT_eSprite& sprite();
    Adafruit_SSD1306& oled();
    void requestOledUpdate();
    void renderFrame(NavState state, AppBase* activeApp, int8_t currentAppIdx, AppBase** allApps, uint8_t appCount);

    // Common UI drawing helpers for Sprite
    void drawHeader(const char* title);
    void drawCard(int16_t x, int16_t y, int16_t w, int16_t h, const char* label = nullptr);
    void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float pct, uint16_t color = 0);
    void drawScrollingText(const char* text, int16_t x, int16_t y, int16_t maxW, uint16_t color, uint8_t size = 1);

    // UI screen button handlers
    void onHomeButton(const ButtonEvent& ev);
    int8_t onDrawerButton(const ButtonEvent& ev, uint8_t appCount);
    int8_t onQuickSettingsButton(const ButtonEvent& ev); // returns 1 if About clicked
    void onAboutManualButton(const ButtonEvent& ev);
    void setDrawerSelection(uint8_t sel);
    void resetDrawer();
    void resetAboutManual();
}
