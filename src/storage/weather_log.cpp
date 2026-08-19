/*
 * WeatherLog — circular binary buffer stored in SPIFFS
 * Each record: 16 bytes (timestamp + temp + humidity + pressure)
 * Max WLOG_MAX_SAMPLES records, oldest overwritten first
 */
#include "weather_log.h"
#include <SPIFFS.h>
#include <time.h>
#include "../../include/config.h"

namespace WeatherLog {

static uint16_t _head  = 0;
static uint16_t _count = 0;

static void loadMeta() {
    File f = SPIFFS.open("/wlog_meta.bin", "r");
    if (!f) return;
    f.read((uint8_t*)&_head,  sizeof _head);
    f.read((uint8_t*)&_count, sizeof _count);
    f.close();
}

static void saveMeta() {
    File f = SPIFFS.open("/wlog_meta.bin", "w");
    if (!f) return;
    f.write((uint8_t*)&_head,  sizeof _head);
    f.write((uint8_t*)&_count, sizeof _count);
    f.close();
}

void begin() { loadMeta(); }

void push(float temp, float humidity, float pressure) {
    WeatherSample s;
    s.timestamp = (uint32_t)time(nullptr);
    s.temp      = temp;
    s.humidity  = humidity;
    s.pressure  = pressure;

    File f = SPIFFS.open(WLOG_FILE, _count == 0 ? "w" : "r+");
    if (!f) { f = SPIFFS.open(WLOG_FILE, "w"); }
    if (!f) return;

    uint32_t offset = (uint32_t)_head * sizeof(WeatherSample);
    f.seek(offset);
    f.write((uint8_t*)&s, sizeof s);
    f.close();

    _head = (_head + 1) % WLOG_MAX_SAMPLES;
    if (_count < WLOG_MAX_SAMPLES) _count++;
    saveMeta();
}

uint16_t read(WeatherSample* out, uint16_t maxCount) {
    if (_count == 0 || !out) return 0;
    File f = SPIFFS.open(WLOG_FILE, "r");
    if (!f) return 0;

    uint16_t toRead = min(_count, maxCount);
    // Start from oldest: (_head - _count + WLOG_MAX_SAMPLES) % WLOG_MAX_SAMPLES
    uint16_t start = (_head + WLOG_MAX_SAMPLES - _count) % WLOG_MAX_SAMPLES;

    for (uint16_t i = 0; i < toRead; i++) {
        uint16_t idx = (start + i) % WLOG_MAX_SAMPLES;
        f.seek((uint32_t)idx * sizeof(WeatherSample));
        f.read((uint8_t*)&out[i], sizeof(WeatherSample));
    }
    f.close();
    return toRead;
}

uint16_t count() { return _count; }

} // namespace WeatherLog
