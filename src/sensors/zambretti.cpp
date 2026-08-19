/*
 * Zambretti Weather Forecaster
 * Reference: https://github.com/sassoftware/open-source-office/blob/master/examples/zambretti/zambretti.c
 * Adapted for rolling circular buffer on ESP32
 */
#include "zambretti.h"
#include <Arduino.h>
#include "../../include/config.h"

namespace Zambretti {

// 24-sample ring buffer (covers ~4h at 10-min intervals)
static float  _buf[24];
static uint8_t _head = 0;
static uint8_t _count = 0;
static int8_t  _lastTrend = 0;

static const char* LABELS[27] = {
    "",                     // 0 unused
    "Settled Fine",         // 1
    "Fine Weather",         // 2
    "Fine, Becoming Less Settled", // 3
    "Fairly Fine, Showery Later",  // 4
    "Showery, Becoming Unsettled", // 5
    "Unsettled, Rain Later",       // 6
    "Rain at Times, Worse Later",  // 7
    "Rain at Times, Becoming Very Unsettled", // 8
    "Very Unsettled, Rain",        // 9
    "Stormy, Possibly Improving",  // 10
    "Stormy, Much Rain",           // 11
    "Becoming Fine",               // 12
    "Fine, Possibly Showers",      // 13
    "Showery Bright Intervals",    // 14
    "Changeable, Mending",         // 15
    "Rather Unsettled, Clearing Later", // 16
    "Unsettled, Probably Improving",    // 17
    "Unsettled, Short Fine Intervals",  // 18
    "Very Unsettled, Rain",             // 19
    "Stormy, Possibly Improving",       // 20
    "Stormy, Much Rain",                // 21
    "Settled Fine",                     // 22
    "Fine Weather",                     // 23
    "Becoming Fine",                    // 24
    "Fairly Fine, Showers",             // 25
    "Showers, Becoming More Unsettled", // 26
};

uint8_t calculate(float p, int8_t& outTrend) {
    // Push to ring buffer
    _buf[_head] = p;
    _head = (_head + 1) % 24;
    if (_count < 24) _count++;

    // Compute trend: compare current vs 6-hour-ago (36 samples @ 10-min = 36, use oldest available)
    float pOld = _buf[_head]; // oldest in ring
    float delta = p - pOld;

    int8_t trend = 0;
    if      (delta >  1.5f) trend = +1;
    else if (delta < -1.5f) trend = -1;
    _lastTrend = trend;
    outTrend   = trend;

    // Z-score
    float Z;
    if      (trend == -1) Z = 127.0f - 0.12f * p;
    else if (trend == +1) Z = 185.0f - 0.16f * p;
    else                  Z = 144.0f - 0.13f * p;

    int8_t z = (int8_t)constrain((int)round(Z), 1, 26);
    return (uint8_t)z;
}

int8_t trend() { return _lastTrend; }

const char* forecastLabel(uint8_t z) {
    if (z < 1 || z > 26) return "Unknown";
    return LABELS[z];
}

const char* forecastIcon(uint8_t z) {
    if (z <= 2)  return "SUN";
    if (z <= 5)  return "PCLD";
    if (z <= 9)  return "RAN";
    if (z <= 11) return "STM";
    if (z <= 14) return "CLD";
    if (z <= 18) return "PCLD";
    return "STM";
}

} // namespace Zambretti
