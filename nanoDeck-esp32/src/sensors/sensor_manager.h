#pragma once
#include "../../include/config.h"

struct WeatherSample {
    uint32_t timestamp;
    float    temp;
    float    humidity;
    float    pressure;
};

namespace SensorManager {
    void begin();
    bool readSensors(SensorData& out);
    const char* getForecastLabel(uint8_t zambretti);
    void logWeather(float temp, float humidity, float pressure);
    uint16_t readWeatherLog(WeatherSample* out, uint16_t maxSamples);
}
