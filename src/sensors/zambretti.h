#pragma once
#include <stdint.h>

namespace Zambretti {
    // Call with current pressure (hPa). Internally maintains a 6-h rolling buffer.
    // Returns Zambretti index 1–26.
    uint8_t calculate(float currentPressure_hPa, int8_t& outTrend);
    int8_t  trend(); // -1 falling, 0 steady, +1 rising (last computed)

    // Human-readable forecast string for index 1-26
    const char* forecastLabel(uint8_t z);
    // Short 4-char icon code: "SUN","CLD","RAN","STM","FOG","SNW"
    const char* forecastIcon(uint8_t z);
}
