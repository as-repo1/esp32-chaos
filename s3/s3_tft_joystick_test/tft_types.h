#pragma once

#include <Arduino.h>

enum TftDriverMode : uint8_t {
  DRV_ST7735_BLACKTAB = 0,  // 128x160
  DRV_ST7735_GREENTAB,      // 128x160
  DRV_ST7735_REDTAB,        // 128x160
  DRV_ST7735_144,           // 128x128
  DRV_ST7789_240,           // 240x240
  DRV_ST7789_320            // 240x320
};

struct JoyReading {
  uint16_t rawX = 2048;
  uint32_t mvX  = 1650;
  bool     hasAdcX = false;

  uint16_t rawY = 2048;
  uint32_t mvY  = 1650;
  bool     hasAdcY = false;
  int      digY = HIGH;

  bool     swPressed = false;
  uint32_t swCount   = 0;
};
