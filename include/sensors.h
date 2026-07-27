#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include <DHT.h>
#include <Adafruit_BMP085.h>
#include "config.h"

class GameSensorManager {
private:
    DHT dht{DHT_PIN, DHT_TYPE};
    Adafruit_BMP085 bmp;
    
    float lastTemp = 25.0f;
    float lastPressure = 1013.0f;
    bool bmpValid = false;

public:
    void begin() {
        dht.begin();
        bmpValid = bmp.begin(BMP085_ULTRAHIGHRES, &Wire);
        if (!bmpValid) {
            Serial.println(F("BMP Sensor not found on I2C"));
        }
        
        // Initial reading for RNG seed
        read();
        
        // Generate true hardware random seed based on environmental noise
        uint32_t envNoise = (uint32_t)(lastTemp * 100) ^ (uint32_t)(lastPressure * 100);
        uint32_t analogNoise = analogRead(34) ^ analogRead(35); // Read floating pins
        
        uint32_t finalSeed = envNoise ^ analogNoise ^ micros();
        randomSeed(finalSeed);
        
        Serial.printf("🎲 RNG Seeded with entropy: %lu\n", finalSeed);
    }

    void read() {
        float t = dht.readTemperature();
        if (!isnan(t)) lastTemp = t;
        
        if (bmpValid) {
            float p = bmp.readPressure() / 100.0f;
            if (p > 300.0f) lastPressure = p;
        }
    }

    float getTemperature() { return lastTemp; }
    float getPressure() { return lastPressure; }
    
    // Easter Egg Conditions
    bool isHeatWave() { return lastTemp >= 35.0f; } // Very hot room
    bool isFreezing() { return lastTemp <= 10.0f; } // Very cold room
};

extern GameSensorManager sensorManager;

#endif // SENSORS_H
