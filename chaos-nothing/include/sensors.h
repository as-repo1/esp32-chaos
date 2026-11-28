#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include <DHT.h>
#include <Adafruit_BMP085.h>
#include "config.h"

enum WeatherForecast {
    FORECAST_STEADY = 0,
    FORECAST_CLEARING = 1,     // Rising barometric pressure
    FORECAST_STORM_ALERT = 2   // Rapidly falling pressure
};

class WorkstationSensorManager {
private:
    DHT dht;
    Adafruit_BMP085 bmp;
    bool bmpInitialized = false;

    unsigned long lastPollTime = 0;
    unsigned long lastTrendSampleTime = 0;

    // Active Telemetry Variables
    float temperatureC = 24.0f;
    float humidityRH = 50.0f;
    float pressureHPa = 1013.25f;
    float altitudeM = 50.0f;
    bool isImperial = false;

    // Historical Trend Ring Buffer (up to 30 points for weather radar)
    static const int HISTORY_SIZE = 30;
    float pressureHistory[HISTORY_SIZE];
    float tempHistory[HISTORY_SIZE];
    int historyCount = 0;
    int historyHead = 0;

    WeatherForecast currentForecast = FORECAST_STEADY;

public:
    WorkstationSensorManager() : dht(DHT_PIN, DHT_TYPE) {}

    bool begin() {
        dht.begin();
        if (bmp.begin()) {
            bmpInitialized = true;
        } else {
            Serial.println("[WARNING] BMP180 sensor initialization failed on I2C.");
        }
        
        // Initial reading and baseline sampling
        pollSensors();
        recordTrendSample();
        return true;
    }

    void update() {
        unsigned long now = millis();
        if (now - lastPollTime >= SENSOR_POLL_MS) {
            lastPollTime = now;
            pollSensors();
        }

        if (now - lastTrendSampleTime >= TREND_SAMPLE_INTERVAL_MS) {
            lastTrendSampleTime = now;
            recordTrendSample();
        }
    }

    void pollSensors() {
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (!isnan(t) && !isnan(h)) {
            temperatureC = t;
            humidityRH = h;
        }

        if (bmpInitialized) {
            float p = bmp.readPressure() / 100.0f; // Convert Pascal to hectoPascal (hPa)
            if (p > 300.0f && p < 1100.0f) {
                pressureHPa = p;
                altitudeM = bmp.readAltitude(101325);
            }
        }
    }

    void recordTrendSample() {
        pressureHistory[historyHead] = pressureHPa;
        tempHistory[historyHead] = temperatureC;
        historyHead = (historyHead + 1) % HISTORY_SIZE;
        if (historyCount < HISTORY_SIZE) {
            historyCount++;
        }
        evaluateWeatherTrend();
    }

    void evaluateWeatherTrend() {
        if (historyCount < 2) {
            currentForecast = FORECAST_STEADY;
            return;
        }
        
        // Compare oldest recorded sample with current reading
        int oldestIdx = (historyCount == HISTORY_SIZE) ? historyHead : 0;
        float oldestPressure = pressureHistory[oldestIdx];
        float deltaP = pressureHPa - oldestPressure;

        if (deltaP > 1.2f) {
            currentForecast = FORECAST_CLEARING; // Clear / sunny weather coming
        } else if (deltaP < -1.2f) {
            currentForecast = FORECAST_STORM_ALERT; // Storm / rainfall approaching
        } else {
            currentForecast = FORECAST_STEADY;
        }
    }

    void toggleUnits() {
        isImperial = !isImperial;
    }

    bool getImperialState() const { return isImperial; }

    float getTemperature() const {
        return isImperial ? (temperatureC * 1.8f + 32.0f) : temperatureC;
    }

    const char* getTempUnit() const {
        return isImperial ? "F" : "C";
    }

    float getHumidity() const { return humidityRH; }
    float getPressureHPa() const { return pressureHPa; }
    
    float getAltitude() const {
        return isImperial ? (altitudeM * 3.28084f) : altitudeM;
    }

    const char* getAltUnit() const {
        return isImperial ? "ft" : "m";
    }

    WeatherForecast getForecast() const { return currentForecast; }

    const char* getForecastString() const {
        switch (currentForecast) {
            case FORECAST_CLEARING:    return "CLEARING / SUN";
            case FORECAST_STORM_ALERT: return "STORM WARNING";
            default:                   return "STEADY / NORM";
        }
    }

    int getHistoryCount() const { return historyCount; }

    float getPressureSample(int index) const {
        if (index < 0 || index >= historyCount) return pressureHPa;
        int actualIdx = (historyCount == HISTORY_SIZE) ? (historyHead + index) % HISTORY_SIZE : index;
        return pressureHistory[actualIdx];
    }
    
    float getTempSample(int index) const {
        if (index < 0 || index >= historyCount) return temperatureC;
        int actualIdx = (historyCount == HISTORY_SIZE) ? (historyHead + index) % HISTORY_SIZE : index;
        float t = tempHistory[actualIdx];
        return isImperial ? (t * 1.8f + 32.0f) : t;
    }

    void clearHistory() {
        historyCount = 0;
        historyHead = 0;
        recordTrendSample();
    }
};

extern WorkstationSensorManager sensorManager;

#endif // SENSORS_H
