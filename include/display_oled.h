#ifndef DISPLAY_OLED_H
#define DISPLAY_OLED_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

class GameOLEDDisplay {
private:
    Adafruit_SSD1306 display;

public:
    GameOLEDDisplay() : display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1) {}

    bool begin() {
        Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
        if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
            Serial.println(F("OLED SSD1306 allocation failed"));
            return false;
        }
        display.clearDisplay();
        display.setTextColor(SSD1306_WHITE);
        display.display();
        return true;
    }

    Adafruit_SSD1306& get() {
        return display;
    }

    void clear() {
        display.clearDisplay();
    }

    void show() {
        display.display();
    }

    void drawText(int x, int y, const char* text, int size = 1) {
        display.setTextSize(size);
        display.setCursor(x, y);
        display.print(text);
    }
    
    void drawTextCentered(int y, const char* text, int size = 1) {
        int charWidth = 6 * size;
        int textWidth = strlen(text) * charWidth;
        int x = (SCREEN_WIDTH - textWidth) / 2;
        if (x < 0) x = 0;
        drawText(x, y, text, size);
    }

    // Standard HUD template
    void renderHUD(const char* gameTitle, long score, int level, int lives = -1) {
        clear();
        
        // Header
        display.fillRect(0, 0, SCREEN_WIDTH, 12, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
        drawTextCentered(2, gameTitle, 1);
        display.setTextColor(SSD1306_WHITE);
        
        // Stats
        char buf[32];
        
        display.setCursor(0, 20);
        snprintf(buf, sizeof(buf), "SCORE: %ld", score);
        display.print(buf);
        
        display.setCursor(0, 35);
        snprintf(buf, sizeof(buf), "LEVEL: %d", level);
        display.print(buf);
        
        if (lives >= 0) {
            display.setCursor(0, 50);
            snprintf(buf, sizeof(buf), "LIVES: %d", lives);
            display.print(buf);
        }
        
        show();
    }
    
    void renderMenuHUD(const char* selectedGame, int wifiRssi) {
        clear();
        drawTextCentered(10, "CHAOS ARCADE", 1);
        display.drawLine(10, 22, 118, 22, SSD1306_WHITE);
        
        drawTextCentered(35, selectedGame, 2);
        
        char buf[32];
        snprintf(buf, sizeof(buf), "WiFi RSSI: %d", wifiRssi);
        drawTextCentered(55, buf, 1);
        
        show();
    }
};

extern GameOLEDDisplay oledDisplay;

#endif // DISPLAY_OLED_H
