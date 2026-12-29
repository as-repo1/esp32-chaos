#pragma once

#include <Arduino.h>

typedef uint16_t neoPixelType;

#define NEO_RGB     ((0 << 6) | (0 << 4) | (1 << 2) | (2))
#define NEO_RBG     ((0 << 6) | (0 << 4) | (2 << 2) | (1))
#define NEO_GRB     ((1 << 6) | (1 << 4) | (0 << 2) | (2))
#define NEO_GBR     ((2 << 6) | (2 << 4) | (0 << 2) | (1))
#define NEO_BRG     ((1 << 6) | (1 << 4) | (2 << 2) | (0))
#define NEO_BGR     ((2 << 6) | (2 << 4) | (1 << 2) | (0))
#define NEO_KHZ800  0x0000

class BekenNeoPixel {
  public:
    BekenNeoPixel(uint16_t n, int8_t pin = 16, neoPixelType t = NEO_GRB + NEO_KHZ800);
    ~BekenNeoPixel();

    void begin();
    void clear();
    void show();
    void updateLength(uint16_t n);
    void updateType(neoPixelType t);
    void setPin(int8_t p);
    void setBrightness(uint8_t b) { _brightness = b; }
    void setPixelColor(uint16_t n, uint8_t r, uint8_t g, uint8_t b);
    uint32_t getPixelColor(uint16_t n) const;

    static uint32_t ColorHSV(uint16_t hue, uint8_t sat = 255, uint8_t val = 255);
    static uint32_t gamma32(uint32_t x);

  private:
    uint16_t _numLEDs = 0;
    int8_t _pin = 16;
    uint8_t _brightness = 255;
    uint8_t _rOffset = 1;
    uint8_t _gOffset = 0;
    uint8_t _bOffset = 2;
    uint8_t *_pixels = nullptr;
    bool _spiReady = false;

    void initSpi();
    void sendByteEncoded(uint8_t val);
};
