#pragma once

#include "wled.h"
#include <U8g2lib.h>
#include <qrcode.h>

#define CHAOS_OLED_PAGES 7

class ChaosOledStudioUsermod : public Usermod {
  private:
    U8G2* u8g2 = nullptr;
    bool enabled = true;
    bool initDone = false;
    bool oledReady = false;
    bool otaBusy = false;

    // Hardware & display configuration (persisted in /cfg.json)
    uint8_t displayType = 0;      // 0 = SH1106 128x64 I2C, 1 = SSD1306 128x64 I2C
    uint8_t i2cAddr = 0x3C;
    uint8_t oledContrast = 200;
    bool oledFlip = false;
    bool oledInv = false;
    bool oledHdr = true;
    bool oledToasts = true;
    uint8_t oledReact = 0;        // 0=AlwaysOn, 1=OffWithLights, 2=Dim30s, 3=Blank60s

    // Page & style configuration
    uint8_t oledPage = 0;         // 0=Card, 1=Clock, 2=Mochi/Faces, 3=Anims, 4=Spectrum, 5=QR, 6=Settings
    uint8_t oledMask = 0x7F;      // Bitmask of visible pages
    uint8_t watchFace = 0;        // 0..5
    uint8_t buddyFace = 0;        // 0=Mochi (cute face), 1=Cyber, 2=Wink, 3=Retro, 4=Kitty
    uint8_t animStyle = 0;        // 0..6
    uint16_t autoCycleSec = 0;    // 0=Off
    uint16_t saverSec = 20;       // Inactivity screensaver (default 20s Mochi)
    uint8_t saverKind = 0;        // 0=Mochi, 1=ActiveFace, 2=ActiveAnim, 3=CycleAnims

    // Dual-button customization (b=0 Left GPIO 4, b=1 Right GPIO 23)
    // Actions: 0=Off, 1=PrevPage, 2=NextPage, 3=Power, 4=NextFx, 5=NextPalette/SubStyle,
    //          6=NextPreset, 7=PetMochi, 8=DimDown, 9=BrightenUp, 10=SetupPage,
    //          11=Nightlight, 12=PrevFx, 13=SmartBriDim
    uint8_t btn1Short = 12;       // Left 1x: Prev Effect
    uint8_t btn1Double = 1;       // Left 2x: Prev OLED Page
    uint8_t btn1Long = 8;         // Left Hold: Dim Down Smooth
    uint8_t btn2Short = 4;        // Right 1x: Next Effect
    uint8_t btn2Double = 2;       // Right 2x: Next OLED Page
    uint8_t btn2Long = 9;         // Right Hold: Brighten Up Smooth
    uint8_t btnCombo = 3;         // Both L+R: Power ON/OFF

    // Optional capacitive touch pin to pet Mochi (-1 = disabled)
    int8_t touchPin = -1;
    bool touchIdleHigh = false;
    uint8_t touchTap1 = 0, touchTap2 = 0, touchHold = 0;

    // Monitor Ambilight config (used by Chaos UI & ambilight_bridge.py)
    uint16_t monS = 1, monE = 36;
    bool monFlip = false;
    uint8_t ambZ = 3, ambBgM = 0;
    uint8_t ambBgR = 255, ambBgG = 165, ambBgB = 80, ambBgBri = 75;
    uint8_t ambSm = 45, ambBst = 135, ambAlw = 0;

    // Sunrise Wake & Daily Schedules + Pomodoro Focus
    bool srEn = false, schEn = false;
    uint8_t srH = 7, srM = 0, srDur = 15;
    uint8_t schOnH = 18, schOnM = 30, schOffH = 23, schOffM = 30;
    int lastSchedMin = -1;
    uint8_t pomoMode = 0;
    uint16_t pomoRem = 0;
    unsigned long pomoTickMs = 0;

    // Runtime UI state
    uint8_t setIdx = 0;
    uint8_t presetCursor = 1;
    bool saverActive = false;
    bool dimmed = false;
    bool sleepOff = false;
    bool petPopup = false;
    unsigned long lastFrameMs = 0;
    unsigned long lastActivityMs = 0;
    unsigned long lastCycleMs = 0;
    unsigned long petUntilMs = 0;
    unsigned long toastUntilMs = 0;
    char toastText[24] = "";

    // Cached QR matrix (version 3 -> 29x29)
    uint8_t qrSize = 0;
    uint8_t qrBits[140] = {0};
    String lastQrText = "";

    // Dual-button tracker
    struct BtnTrack {
      bool lastRaw = false;
      bool state = false;
      bool longFired = false;
      unsigned long debMs = 0;
      unsigned long pressMs = 0;
      unsigned long relMs = 0;
      unsigned long holdTickMs = 0;
      uint8_t taps = 0;
    } btns[2];
    bool comboFired = false;

    // Config string keys
    static const char _name[];
    static const char _enabled[];

    void initOledHardware();
    void applyHardwareSettings();
    void wakeFromActivity();
    void showToast(const char* msg);
    void triggerPet(unsigned long durMs, bool allowPopup);
    void stepPage(int8_t dir);
    void cycleSubStyle(int8_t dir);
    void stepSetting(int8_t dir);
    void applySetting();
    void execAction(uint8_t act, bool isHoldStep);
    void pollTouch();
    void runAutomations(unsigned long nowMs);

    void getEffectName(char* out, size_t maxLen);
    void getPaletteName(char* out, size_t maxLen);
    void ensureQrCached(const String& txt);

    void drawHeader(uint8_t page, bool showDivider);
    void drawDots(uint8_t page);
    void drawHeart(int cx, int cy);
    void drawSparkle(int cx, int cy, bool big);

    void drawCardPage(unsigned long nowMs);
    void drawWatchfacePage(unsigned long nowMs);
    void drawBuddyFacePage(unsigned long nowMs);
    void drawAnimPage(unsigned long nowMs);
    void drawSpectrumPage();
    void drawQrPage();
    void drawSettingsPage();

  public:
    void setup() override;
    void loop() override;
    void connected() override;
    bool handleButton(uint8_t b) override;
    void onStateChange(uint8_t mode) override;
    void onUpdateBegin(bool init) override;
    void addToJsonInfo(JsonObject& root) override;
    void addToJsonState(JsonObject& root) override;
    void readFromJsonState(JsonObject& root) override;
    void addToConfig(JsonObject& root) override;
    bool readFromConfig(JsonObject& root) override;
    void appendConfigData(Print& settingsScript) override;
    uint16_t getId() override { return USERMOD_ID_FOUR_LINE_DISP; }
};
