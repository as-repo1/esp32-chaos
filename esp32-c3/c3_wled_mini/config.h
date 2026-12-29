#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>

// ====================================================================
// ESP32-C3 SuperMini Hardware Pin Configuration
// ====================================================================

// Onboard Blue Status LED (Active LOW on ESP32-C3 SuperMini)
#define LED_BUILTIN_PIN    8
#define LED_ACTIVE_LOW     true

// Optional External WS2812B Addressable LED Data Pin
#define WS2812_DATA_PIN    1

// I2S Audio Pins (MAX98357A Class-D Amp - reserved for audio expansion)
#define I2S_BCLK_PIN       2   // Bit Clock
#define I2S_LRC_PIN        3   // Left/Right Clock (Word Select / WS)
#define I2S_DIN_PIN        4   // Data In

// DRV8833 Dual H-Bridge Default Pins (Micro Stepper / Dual DC Motors)
#define MOTOR_IN1_PIN      5   // Phase A+ / Motor A IN1
#define MOTOR_IN2_PIN      6   // Phase A- / Motor A IN2
#define MOTOR_IN3_PIN      7   // Phase B+ / Motor B IN1
#define MOTOR_IN4_PIN      0   // Phase B- / Motor B IN2

// TTP223 Capacitive Touch Sensor
#define TOUCH_PIN          10  // Goes HIGH on touch

// Wi-Fi Station Credentials
#define WIFI_SSID          "v20p"
#define WIFI_PASS          "honululu"

// Fallback SoftAP Credentials
#define DEVICE_NAME        "c3-mini"
#define AP_SSID            "C3-Mini-AP"
#define AP_PASS            "wled1234"
