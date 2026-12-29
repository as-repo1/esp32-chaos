#include "BekenNeoPixel.h"

extern "C" {
#include <include.h>
#include <arm_arch.h>
#include <drv_model_pub.h>
#include <gpio_pub.h>
#include <icu_pub.h>
#include <spi_pub.h>
}

// Beken BK7231T SPI hardware register definitions (from spi.h)
#ifndef SPI_BASE
#define SPI_BASE       (0x00802700)
#define SPI_CTRL       (SPI_BASE + 0 * 4)
#define SPI_STAT       (SPI_BASE + 1 * 4)
#define SPI_DAT        (SPI_BASE + 2 * 4)
#define SPI_CKR_POSI   (8)
#define MSTEN          (0x01UL << 22)
#define SPIEN          (0x01UL << 23)
#define TXFIFO_FULL    (0x01UL << 1)
#define SPIBUSY        (0x01UL << 15)
#endif

static const uint8_t PROGMEM _NeoGammaTable[256] = {
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1,   1,   1,   1,
    1,   1,   1,   1,   1,   1,   1,   1,   1,   2,   2,   2,   2,   2,   2,   2,
    2,   3,   3,   3,   3,   3,   3,   3,   4,   4,   4,   4,   4,   5,   5,   5,
    5,   6,   6,   6,   6,   7,   7,   7,   7,   8,   8,   8,   9,   9,   9,  10,
   10,  10,  11,  11,  11,  12,  12,  13,  13,  13,  14,  14,  15,  15,  16,  16,
   17,  17,  18,  18,  19,  19,  20,  20,  21,  21,  22,  22,  23,  24,  24,  25,
   25,  26,  27,  27,  28,  29,  29,  30,  31,  32,  32,  33,  34,  35,  35,  36,
   37,  38,  39,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  50,
   51,  52,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  66,  67,  68,
   69,  70,  72,  73,  74,  75,  77,  78,  79,  81,  82,  83,  85,  86,  87,  89,
   90,  92,  93,  95,  96,  98,  99, 101, 102, 104, 105, 107, 109, 110, 112, 114,
  115, 117, 119, 120, 122, 124, 126, 127, 129, 131, 133, 135, 137, 138, 140, 142,
  144, 146, 148, 150, 152, 154, 156, 158, 160, 162, 164, 167, 169, 171, 173, 175,
  177, 180, 182, 184, 186, 189, 191, 193, 196, 198, 200, 203, 205, 208, 210, 213,
  215, 218, 220, 223, 225, 228, 231, 233, 236, 239, 241, 244, 247, 249, 252, 255
};

BekenNeoPixel::BekenNeoPixel(uint16_t n, int8_t pin, neoPixelType t) {
    _pin = pin;
    updateType(t);
    updateLength(n);
}

BekenNeoPixel::~BekenNeoPixel() {
    free(_pixels);
}

void BekenNeoPixel::updateType(neoPixelType t) {
    _rOffset = (t >> 4) & 0x03;
    _gOffset = (t >> 2) & 0x03;
    _bOffset = t & 0x03;
}

void BekenNeoPixel::updateLength(uint16_t n) {
    if (_pixels && _numLEDs == n) return;
    free(_pixels);
    _numLEDs = n;
    _pixels = (uint8_t *)calloc(n, 3);
}

void BekenNeoPixel::setPin(int8_t p) {
    _pin = p;
}

void BekenNeoPixel::initSpi() {
    // Hold MOSI pin cleanly LOW before handing P14-P17 over to SPI
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, LOW);

    // Enable SPI clock powered from 26MHz XTAL, div=3 => 3.25MHz (307.7ns/bit)
    UINT32 param = PWD_SPI_CLK_BIT;
    sddev_control(ICU_DEV_NAME, CMD_CLK_PWR_UP, &param);
    param = PCLK_POSI_SPI;
    sddev_control(ICU_DEV_NAME, CMD_CONF_PCLK_26M, &param);

    UINT32 gmode = GFUNC_MODE_SPI;
    sddev_control(GPIO_DEV_NAME, CMD_GPIO_ENABLE_SECOND, &gmode);

    // Master mode, SPI enabled, 8-bit, CKPOL=0, CKPHA=0, div=3 (26M / (2*(3+1)) = 3.25MHz)
    REG_WRITE(SPI_CTRL, MSTEN | SPIEN | (3UL << SPI_CKR_POSI));
    while (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }
    _spiReady = true;
}

void BekenNeoPixel::begin() {
    initSpi();
    clear();
}

void BekenNeoPixel::clear() {
    if (_pixels && _numLEDs) memset(_pixels, 0, _numLEDs * 3);
}

void BekenNeoPixel::setPixelColor(uint16_t n, uint8_t r, uint8_t g, uint8_t b) {
    if (!_pixels || n >= _numLEDs) return;
    if (_brightness != 255) {
        r = (r * _brightness) >> 8;
        g = (g * _brightness) >> 8;
        b = (b * _brightness) >> 8;
    }
    uint8_t *p = &_pixels[n * 3];
    p[_rOffset] = r;
    p[_gOffset] = g;
    p[_bOffset] = b;
}

uint32_t BekenNeoPixel::getPixelColor(uint16_t n) const {
    if (!_pixels || n >= _numLEDs) return 0;
    const uint8_t *p = &_pixels[n * 3];
    return ((uint32_t)p[_rOffset] << 16) | ((uint32_t)p[_gOffset] << 8) | (uint32_t)p[_bOffset];
}

static inline void writeSpiByteWait(uint8_t val) {
    uint32_t spin = 0;
    while (REG_READ(SPI_STAT) & TXFIFO_FULL) {
        if (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }
        if (++spin > 50000UL) break;
    }
    if (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }
    REG_WRITE(SPI_DAT, val);
}

inline void BekenNeoPixel::sendByteEncoded(uint8_t b) {
    // Encode 8 WS2812 bits into 32 SPI bits (4 bytes) @ 3.25MHz (307.7ns/bit = 812.5kHz):
    // 0 -> 1000 (308ns H / 923ns L)   [WS2812B-V5 spec: T0H 220-380ns, T0L 580-1000ns]
    // 1 -> 1100 (615ns H / 615ns L)   [WS2812B-V5 spec: T1H 580-1000ns, T1L 580-1000ns]
    static const uint8_t nib[4] = { 0x88, 0x8C, 0xC8, 0xCC };
    writeSpiByteWait(nib[(b >> 6) & 0x03]);
    writeSpiByteWait(nib[(b >> 4) & 0x03]);
    writeSpiByteWait(nib[(b >> 2) & 0x03]);
    writeSpiByteWait(nib[b & 0x03]);
}

void BekenNeoPixel::show() {
    if (!_pixels || !_numLEDs) return;
    if (!_spiReady) initSpi();

    size_t totalBytes = (size_t)_numLEDs * 3;
    GLOBAL_INT_DECLARATION();
    GLOBAL_INT_DISABLE();
    while (REG_READ(SPI_STAT) & SPIBUSY) {}
    while (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }

    // 8 lead LOW bytes (~20us idle low) -> encoded pixels -> 8 trail LOW bytes (~20us)
    for (int p = 0; p < 8; p++) writeSpiByteWait(0x00);
    for (size_t i = 0; i < totalBytes; i++) {
        sendByteEncoded(_pixels[i]);
    }
    for (int p = 0; p < 8; p++) writeSpiByteWait(0x00);

    uint32_t spin = 0;
    while ((!(REG_READ(SPI_STAT) & (1UL << 0)) || (REG_READ(SPI_STAT) & SPIBUSY)) && ++spin < 200000UL) {
        if (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }
    }
    while (!(REG_READ(SPI_STAT) & (1UL << 2))) { (void)REG_READ(SPI_DAT); }
    GLOBAL_INT_RESTORE();
    delayMicroseconds(400); // WS2812B-V5 safe >=280us latch reset
}

uint32_t BekenNeoPixel::ColorHSV(uint16_t hue, uint8_t sat, uint8_t val) {
    uint8_t r, g, b;
    hue = (hue * 1530L + 32768) / 65536;
    if (hue < 510) {
        b = 0;
        if (hue < 255) { r = 255; g = hue; }
        else           { r = 510 - hue; g = 255; }
    } else if (hue < 1020) {
        r = 0;
        if (hue < 765) { g = 255; b = hue - 510; }
        else           { g = 1020 - hue; b = 255; }
    } else if (hue < 1530) {
        g = 0;
        if (hue < 1275) { b = 255; r = hue - 1020; }
        else            { b = 1530 - hue; r = 255; }
    } else {
        r = 255; g = 0; b = 0;
    }

    uint32_t v1 = 1 + val;
    uint16_t s1 = 1 + sat;
    uint8_t s2 = 255 - sat;
    return ((((((r * s1) >> 8) + s2) * v1) & 0xff00) << 8) |
           (((((g * s1) >> 8) + s2) * v1) & 0xff00) |
           ((((((b * s1) >> 8) + s2) * v1) >> 8) & 0xff);
}

uint32_t BekenNeoPixel::gamma32(uint32_t x) {
    uint8_t *y = (uint8_t *)&x;
    for (uint8_t i = 0; i < 4; i++) y[i] = _NeoGammaTable[y[i]];
    return x;
}
