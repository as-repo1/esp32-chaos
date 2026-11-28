#pragma once
#include "app_base.h"

// ── AppPet (Virtual Desk Pet) ────────────────────────────────────────────────
class AppPet : public AppBase {
    uint32_t _lastTick = 0;
    uint32_t _blinkTimer = 0;
    bool _isBlinking = false;
    
    // Pet Stats (0-100)
    int8_t _happiness = 100;
    
    // Mood states
    enum Mood { HAPPY, NEUTRAL, GRUMPY, HOT, COLD };
    Mood _currentMood = HAPPY;
    
    uint32_t _messageTimer = 0;
    char _message[32] = "";

    void _updateMood();
    
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    const char* getTitle() override { return "Desk Pet"; }
    const char* getIconChar() override { return "P"; }
    const char* getCategory() override { return "Fun"; }
    const char* getDesc() override { return "Tamagotchi-style companion"; }
    const char* getOledHint() override { return "< poke    > pet/soothe"; }
};

// ── AppGame (Nano Jumper) ────────────────────────────────────────────────────
class AppGame : public AppBase {
    // Game State
    enum GameState { MENU, PLAYING, GAMEOVER };
    GameState _state = MENU;
    
    // Player
    float _playerY = 0;
    float _playerVy = 0;
    bool _isDucking = false;
    
    // Obstacles
    float _obsX = 0;
    uint8_t _obsType = 0; // 0=ground, 1=high
    
    // Score
    uint32_t _score = 0;
    uint32_t _highScore = 0;
    
    uint32_t _lastFrame = 0;

    void _resetGame();
    
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    void renderOLED(Adafruit_SSD1306& oled) override;
    const char* getTitle() override { return "Dino Run"; }
    const char* getIconChar() override { return "G"; }
    const char* getCategory() override { return "Fun"; }
    const char* getDesc() override { return "60FPS Endless Runner"; }
    const char* getOledHint() override { return "< duck    > jump"; }
};
