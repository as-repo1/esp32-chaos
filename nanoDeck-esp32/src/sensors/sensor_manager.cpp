#include "sensor_manager.h"
#include <Adafruit_BMP280.h>
#include <DHT.h>
#include <SPIFFS.h>
#include <cmath>

static Adafruit_BMP280 _bmp;
static DHT             _dht(PIN_DHT, DHT_TYPE);
static bool            _bmpOk = false;

// ── Zambretti Forecasting Table ──────────────────────────────────────────────
static const char* FORECASTS[] = {
    "Unknown",
    "Settled Fine", "Fine Weather", "Fine, Becoming Less Settled",
    "Fairly Fine, Showery Later", "Showery, Becoming Unsettled",
    "Unsettled, Rain Later", "Rain at Times, Worse Later",
    "Rain at Times, Very Unsettled", "Very Unsettled, Rain",
    "Settled Fine", "Fine Weather", "Fine, Becoming Less Settled",
    "Fairly Fine, Showery Later", "Showery Bright Intervals",
    "Changeable, Mending", "Rather Unsettled, Clearing",
    "Unsettled, Probably Improving", "Unsettled, Short Intervals",
    "Very Unsettled, Rain", "Stormy, Possibly Improving",
    "Stormy, Much Rain", "Settled Fine", "Fine Weather",
    "Fine, Showery Later", "Showery, Rain", "Changeable"
};

// Rolling pressure buffer for trend calculation (24 samples @ 10 min = 4 hours)
static float   _pBuf[24] = {0};
static uint8_t _pIdx     = 0;
static uint8_t _pCount   = 0;

namespace SensorManager {

void begin() {
    _dht.begin();
    if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (_bmp.begin(0x76) || _bmp.begin(0x77)) {
            _bmpOk = true;
            _bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                             Adafruit_BMP280::SAMPLING_X2,
                             Adafruit_BMP280::SAMPLING_X16,
                             Adafruit_BMP280::FILTER_X16,
                             Adafruit_BMP280::STANDBY_MS_500);
            Serial.println("[BMP280] initialized");
        } else {
            Serial.println("[BMP280] sensor not found");
        }
        xSemaphoreGive(g_i2cMtx);
    }
}

static uint8_t calcZambretti(float pressure, int8_t& trend) {
    _pBuf[_pIdx] = pressure;
    _pIdx = (_pIdx + 1) % 24;
    if (_pCount < 24) _pCount++;

    if (_pCount >= 6) {
        uint8_t oldIdx = (_pIdx + 24 - _pCount) % 24;
        float delta = pressure - _pBuf[oldIdx];
        if (delta > 1.5f)       trend = 1;   // rising
        else if (delta < -1.5f) trend = -1;  // falling
        else                    trend = 0;   // steady
    } else {
        trend = 0;
    }

    float z;
    if (trend < 0)      z = 127.0f - 0.12f * pressure;
    else if (trend > 0) z = 185.0f - 0.16f * pressure;
    else                z = 144.0f - 0.13f * pressure;

    int iz = (int)roundf(z);
    if (iz < 1)  iz = 1;
    if (iz > 26) iz = 26;
    return (uint8_t)iz;
}

bool readSensors(SensorData& out) {
    float t = _dht.readTemperature();
    float h = _dht.readHumidity();

    if (!std::isnan(t)) out.temperature = t;
    if (!std::isnan(h)) out.humidity    = h;

    if (_bmpOk) {
        float press = 1013.25f;
        float alt = 0.0f;
        bool readOk = false;

        if (g_i2cMtx && xSemaphoreTake(g_i2cMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
            press = _bmp.readPressure() / 100.0f; // Pa to hPa
            alt = _bmp.readAltitude(1013.25f);
            xSemaphoreGive(g_i2cMtx);
            readOk = true;
        }

        if (readOk) {
            out.pressure = press;
            out.altitude = alt;
            out.zambretti = calcZambretti(out.pressure, out.trend);
        }
    } else {
        out.pressure = 1013.25f;
        out.altitude = 0.0f;
        out.zambretti = 1;
        out.trend = 0;
    }

    out.updatedAt = millis();
    out.valid = true;
    return true;
}

const char* getForecastLabel(uint8_t zambretti) {
    if (zambretti > 26) zambretti = 0;
    return FORECASTS[zambretti];
}

// ── Circular Weather Log ─────────────────────────────────────────────────────
struct WLogMeta {
    uint16_t head;
    uint16_t count;
};

void logWeather(float temp, float humidity, float pressure) {
    WLogMeta meta = {0, 0};
    if (SPIFFS.exists("/wlog_meta.bin")) {
        File mf = SPIFFS.open("/wlog_meta.bin", "r");
        if (mf) {
            // Guard against truncated / corrupt meta file
            if (mf.read((uint8_t*)&meta, sizeof(meta)) != sizeof(meta)) {
                meta = {0, 0};
            }
            mf.close();
        }
    }

    WeatherSample s;
    s.timestamp = (uint32_t)time(nullptr);
    s.temp      = temp;
    s.humidity  = humidity;
    s.pressure  = pressure;

    File f = SPIFFS.open("/wlog.bin", SPIFFS.exists("/wlog.bin") ? "r+" : "w");
    if (f) {
        f.seek(meta.head * sizeof(WeatherSample), SeekSet);
        size_t written = f.write((const uint8_t*)&s, sizeof(s));
        f.close();

        // Only advance the ring-buffer head if the write actually succeeded
        if (written == sizeof(s)) {
            meta.head = (meta.head + 1) % WLOG_MAX_SAMPLES;
            if (meta.count < WLOG_MAX_SAMPLES) meta.count++;

            File mf = SPIFFS.open("/wlog_meta.bin", "w");
            if (mf) { mf.write((const uint8_t*)&meta, sizeof(meta)); mf.close(); }
        }
    }
}

uint16_t readWeatherLog(WeatherSample* out, uint16_t maxSamples) {
    if (!SPIFFS.exists("/wlog.bin") || !SPIFFS.exists("/wlog_meta.bin")) return 0;

    WLogMeta meta = {0, 0};
    File mf = SPIFFS.open("/wlog_meta.bin", "r");
    if (mf) {
        if (mf.read((uint8_t*)&meta, sizeof(meta)) != sizeof(meta)) {
            meta = {0, 0};
        }
        mf.close();
    }

    uint16_t toRead = (meta.count < maxSamples) ? meta.count : maxSamples;
    if (toRead == 0) return 0;

    File f = SPIFFS.open("/wlog.bin", "r");
    if (!f) return 0;

    uint16_t start = (meta.head + WLOG_MAX_SAMPLES - meta.count) % WLOG_MAX_SAMPLES;
    for (uint16_t i = 0; i < toRead; i++) {
        uint16_t idx = (start + i) % WLOG_MAX_SAMPLES;
        f.seek(idx * sizeof(WeatherSample), SeekSet);
        f.read((uint8_t*)&out[i], sizeof(WeatherSample));
    }
    f.close();
    return toRead;
}

} // namespace SensorManager
