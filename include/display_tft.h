#ifndef DISPLAY_TFT_H
#define DISPLAY_TFT_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include "config.h"

// Standard Game Colors (RGB565)
#define COLOR_BLACK   0x0000
#define COLOR_WHITE   0xFFFF
#define COLOR_RED     0xF800
#define COLOR_GREEN   0x07E0
#define COLOR_BLUE    0x001F
#define COLOR_YELLOW  0xFFE0
#define COLOR_CYAN    0x07FF
#define COLOR_MAGENTA 0xF81F
#define COLOR_GRAY    0x8410

class GameTFTDisplay {
private:
    Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS_PIN, TFT_DC_PIN, TFT_MOSI_PIN, TFT_SCLK_PIN, TFT_RST_PIN);
    
public:
    void begin() {
        SPI.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, TFT_CS_PIN);
        tft.initR(TFT_INIT_TAB);
        tft.setRotation(TFT_ROTATION);
        tft.fillScreen(COLOR_BLACK);
    }

    Adafruit_ST7735& get() {
        return tft;
    }

    void clear() {
        tft.fillScreen(COLOR_BLACK);
    }

    void drawText(int x, int y, const char* text, uint16_t color, int size = 1) {
        tft.setCursor(x, y);
        tft.setTextColor(color);
        tft.setTextSize(size);
        tft.print(text);
    }
    
    void drawTextCentered(int y, const char* text, uint16_t color, int size = 1) {
        int charWidth = 6 * size; // Default font is 5x7 plus 1px spacing
        int textWidth = strlen(text) * charWidth;
        int x = (TFT_WIDTH - textWidth) / 2;
        if (x < 0) x = 0;
        drawText(x, y, text, color, size);
    }
};

extern GameTFTDisplay tftDisplay;

#endif // DISPLAY_TFT_H
