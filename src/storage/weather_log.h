#pragma once
#include <stdint.h>

struct WeatherSample {
    uint32_t timestamp;   // unix epoch
    float    temp;
    float    humidity;
    float    pressure;
};

namespace WeatherLog {
    void begin();
    void push(float temp, float humidity, float pressure);
    // Returns number of samples read (up to maxCount)
    uint16_t read(WeatherSample* out, uint16_t maxCount);
    uint16_t count();
}
