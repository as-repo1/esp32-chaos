#pragma once
#include <TFT_eSPI.h>
namespace Toast {
    void show(const char* msg, uint32_t durationMs = 1800);
    void render(TFT_eSPI& tft);   // call every frame; draws if active
}
