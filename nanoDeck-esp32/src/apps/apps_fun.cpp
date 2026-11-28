#include "apps_fun.h"
#include "../display/display_manager.h"
#include "../sensors/sensor_manager.h"
#include <Arduino.h>

// ============================================================================
// AppPet (Virtual Desk Pet)
// ============================================================================
void AppPet::onEnter() {
    _lastTick = millis();
    _blinkTimer = millis() + 3000;
}

void AppPet::_updateMood() {
    // Determine mood based on happiness and environmental sensors
    if (_happiness <= 20) {
        _currentMood = GRUMPY;
    } else if (g_sensor.valid) {
        if (g_sensor.temperature > 27.0f) {
            _currentMood = HOT;
        } else if (g_sensor.temperature < 18.0f) {
            _currentMood = COLD;
        } else {
            _currentMood = HAPPY;
        }
    } else {
        _currentMood = (_happiness > 50) ? HAPPY : NEUTRAL;
    }
}

void AppPet::onButtonLeft(bool isHold) {
    // Poke / Annoy
    _happiness -= 20;
    if (_happiness < 0) _happiness = 0;
    strlcpy(_message, "Stop poking me!", sizeof(_message));
    _messageTimer = millis() + 2000;
    _updateMood();
}

void AppPet::onButtonRight(bool isLong) {
    // Pet / Soothe
    _happiness += 30;
    if (_happiness > 100) _happiness = 100;
    strlcpy(_message, "Yayy! *purr*", sizeof(_message));
    _messageTimer = millis() + 2000;
    _updateMood();
}

void AppPet::renderTFT(TFT_eSprite& spr) {
    uint32_t now = millis();
    
    // Natural happiness decay
    if (now - _lastTick > 10000) { // Every 10 seconds
        _lastTick = now;
        if (_happiness > 0) _happiness -= 2;
        _updateMood();
    }
    
    // Blinking logic
    if (now > _blinkTimer) {
        _isBlinking = !_isBlinking;
        _blinkTimer = now + (_isBlinking ? 150 : (2000 + random(3000)));
    }

    const ThemePalette& T = theme();
    
    // Draw Background Scene
    if (_currentMood == HOT) {
        spr.fillSprite(spr.color565(255, 100, 100)); // Reddish background
    } else if (_currentMood == COLD) {
        spr.fillSprite(spr.color565(100, 150, 255)); // Blueish background
    } else {
        spr.fillSprite(T.surface); // Normal background
    }
    
    // Draw Pet Body (Blocky Tamagotchi style)
    int px = TFT_W / 2;
    int py = TFT_H / 2 + 10;
    
    uint16_t bodyColor = T.primary;
    if (_currentMood == GRUMPY) bodyColor = T.accent;
    
    // Bouncing animation
    int bounce = (millis() / 200) % 4; 
    if (bounce == 3) bounce = 1;
    if (_currentMood == GRUMPY) bounce = 0;
    
    py += bounce;
    
    // Base body (32x32 pixel art scale, let's draw rectangles)
    spr.fillRect(px - 20, py - 20, 40, 40, bodyColor);
    spr.fillRect(px - 24, py - 16, 48, 32, bodyColor);
    spr.fillRect(px - 16, py - 24, 32, 48, bodyColor);
    
    // Eyes
    uint16_t eyeColor = T.bg;
    int eyeY = py - 8;
    if (_isBlinking) {
        spr.drawFastHLine(px - 12, eyeY + 4, 8, eyeColor);
        spr.drawFastHLine(px + 4, eyeY + 4, 8, eyeColor);
    } else {
        if (_currentMood == GRUMPY) {
            // Angry eyes
            spr.drawLine(px - 14, eyeY - 2, px - 6, eyeY + 2, eyeColor);
            spr.drawLine(px + 14, eyeY - 2, px + 6, eyeY + 2, eyeColor);
            spr.fillRect(px - 12, eyeY, 6, 6, eyeColor);
            spr.fillRect(px + 6, eyeY, 6, 6, eyeColor);
        } else {
            // Normal eyes
            spr.fillRect(px - 12, eyeY, 8, 8, eyeColor);
            spr.fillRect(px + 4, eyeY, 8, 8, eyeColor);
        }
    }
    
    // Mouth
    int mouthY = py + 8;
    if (_currentMood == HAPPY || _currentMood == NEUTRAL) {
        spr.fillRect(px - 4, mouthY, 8, 4, eyeColor);
        spr.drawPixel(px - 4, mouthY - 1, eyeColor);
        spr.drawPixel(px + 3, mouthY - 1, eyeColor);
    } else if (_currentMood == GRUMPY) {
        spr.fillRect(px - 4, mouthY, 8, 2, eyeColor);
    } else if (_currentMood == HOT) {
        // Panting
        spr.fillRect(px - 6, mouthY, 12, 6, eyeColor);
        spr.fillRect(px - 2, mouthY + 2, 4, 6, spr.color565(255, 100, 100)); // Tongue
    } else if (_currentMood == COLD) {
        // Shivering / small mouth
        spr.fillRect(px - 2, mouthY, 4, 2, eyeColor);
    }
    
    // Status Text
    if (_messageTimer > now) {
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        int tw = strlen(_message) * 6;
        spr.drawString(_message, px - tw/2, py - 35);
    } else if (_currentMood == HOT) {
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString("So hot...", px - 25, py - 35);
    } else if (_currentMood == COLD) {
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        spr.drawString("Brrr...", px - 20, py - 35);
    }
    
    // Header
    DisplayManager::drawHeader("Desk Pet");
}

void AppPet::renderOLED(Adafruit_SSD1306& oled) {
    oled.setCursor(0, 0);
    oled.println("--- PET STATS ---");
    oled.printf("Happiness: %d%%\n", _happiness);
    
    oled.print("Mood: ");
    switch(_currentMood) {
        case HAPPY:   oled.println("Happy"); break;
        case NEUTRAL: oled.println("Neutral"); break;
        case GRUMPY:  oled.println("Grumpy"); break;
        case HOT:     oled.println("Too Hot!"); break;
        case COLD:    oled.println("Freezing!"); break;
    }
    
    if (g_sensor.valid) {
        oled.printf("Room: %.1f C\n", g_sensor.temperature);
    }
}

// ============================================================================
// AppGame (Nano Jumper)
// ============================================================================
void AppGame::_resetGame() {
    _state = PLAYING;
    _playerY = 0;
    _playerVy = 0;
    _isDucking = false;
    _obsX = TFT_W;
    _obsType = 0;
    _score = 0;
    _lastFrame = millis();
}

void AppGame::onEnter() {
    _state = MENU;
}

void AppGame::onButtonLeft(bool isHold) {
    if (_state == PLAYING) {
        _isDucking = true; // Drop fast or duck
        if (_playerY > 0) _playerVy -= 2.0f; // Fast fall
    }
}

void AppGame::onButtonRight(bool isLong) {
    if (_state == MENU || _state == GAMEOVER) {
        _resetGame();
    } else if (_state == PLAYING) {
        if (_playerY == 0) { // On ground
            _playerVy = 4.5f; // Jump force
        }
    }
}

void AppGame::renderTFT(TFT_eSprite& spr) {
    uint32_t now = millis();
    float dt = (now - _lastFrame) / 16.0f; // normalize to 60fps
    if (dt > 3.0f) dt = 3.0f; // Cap delta
    _lastFrame = now;

    const ThemePalette& T = theme();
    spr.fillSprite(T.bg);
    
    int groundY = TFT_H - 30;
    
    // Draw Ground
    spr.drawFastHLine(0, groundY, TFT_W, T.dim);
    
    if (_state == MENU) {
        spr.setTextColor(T.primary);
        spr.setTextSize(2);
        spr.drawString("JUMPER", 25, 40);
        spr.setTextSize(1);
        spr.setTextColor(T.text);
        spr.drawString("Press Right to Start", 6, 80);
    } 
    else if (_state == PLAYING || _state == GAMEOVER) {
        if (_state == PLAYING) {
            // Physics
            _playerY += _playerVy * dt;
            _playerVy -= 0.25f * dt; // Gravity
            
            if (_playerY <= 0) {
                _playerY = 0;
                _playerVy = 0;
                _isDucking = false;
            }
            
            // Obstacle logic
            float speed = 3.0f + (_score / 200.0f);
            if (speed > 7.0f) speed = 7.0f;
            
            _obsX -= speed * dt;
            if (_obsX < -20) {
                _obsX = TFT_W + random(50);
                _obsType = random(2); // 0 = ground, 1 = high (pterodactyl style)
            }
            
            _score++;
        }
        
        // Draw Player
        int py = groundY - _playerY - 20;
        int px = 20;
        int pw = 16, ph = 20;
        if (_isDucking && _playerY == 0) {
            py += 10;
            ph -= 10;
        }
        spr.fillRect(px, py, pw, ph, T.primary);
        
        // Draw Obstacle
        int ox = (int)_obsX;
        int oy = groundY - 20;
        int ow = 12, oh = 20;
        if (_obsType == 1) { // High obstacle
            oy -= 25;
            oh = 10;
        }
        spr.fillRect(ox, oy, ow, oh, T.accent);
        
        // Collision Detection
        if (_state == PLAYING) {
            if (px < ox + ow && px + pw > ox && py < oy + oh && py + ph > oy) {
                _state = GAMEOVER;
                if (_score > _highScore) _highScore = _score;
            }
        }
        
        // Score
        spr.setTextColor(T.text);
        spr.setTextSize(1);
        char sb[32];
        snprintf(sb, sizeof(sb), "HI: %05d  %05d", _highScore, _score);
        spr.drawString(sb, TFT_W - (strlen(sb)*6) - 4, 4);
        
        if (_state == GAMEOVER) {
            spr.fillRoundRect(20, 50, TFT_W - 40, 40, 4, T.surface);
            spr.setTextColor(T.accent);
            spr.drawString("GAME OVER", 35, 60);
            spr.setTextColor(T.dim);
            spr.drawString("> to Retry", 35, 75);
        }
    }
}

void AppGame::renderOLED(Adafruit_SSD1306& oled) {
    oled.setCursor(0, 10);
    oled.setTextSize(2);
    oled.printf("%05d\n", _score);
    oled.setTextSize(1);
    oled.printf("HI: %05d\n", _highScore);
    if (_state == GAMEOVER) {
        oled.println("\n[ CRASHED ]");
    } else if (_state == PLAYING) {
        oled.println("\n[ RUNNING ]");
    } else {
        oled.println("\n[ READY ]");
    }
}
