#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <BLEScan.h>
#include <Wire.h>
#include <time.h>
#include <qrcode.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

// ====================================================================
// CHAOS LIGHT — CONFIGURATION & DEFAULTS (ESP32-C3 SuperMini + BLE)
// ====================================================================

#define MAX_LEDS            300
#define DEFAULT_LED_COUNT   59
#define DEFAULT_LED_PIN     2
#define DEFAULT_MAX_MA      1200

#define OLED_SDA_PIN        3
#define OLED_SCL_PIN        4
#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_NUM_PAGES      7

#define JOY_X_PIN           0
#define JOY_Y_PIN           1
#define JOY_SW_PIN          5
#define DEFAULT_TOUCH_PIN   6
#define BAT_ADC_PIN         0

#define NUM_SCENES          18
#define NUM_PRESETS         6

#define UDP_WLED_PORT       21324
#define UDP_DDP_PORT        4048
#define WS_PORT             81

#define DEFAULT_TZ_OFFSET   19800  // IST (UTC+5:30)

// BLE GATT Service & Characteristic UUIDs (Web Bluetooth + BLE Control)
#define BLE_DEVICE_NAME     "Chaos Light"
#define BLE_SERVICE_UUID    "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CHAR_UUID       "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// Multi-Wi-Fi Station Defaults
static const char* const DEFAULT_SSIDS[] = { "v20p", "ichaos" };
static const char* const DEFAULT_PASSWORDS[] = { "honululu", "honululu" };
static const int NUM_DEFAULT_WIFI = 2;

// Fallback SoftAP
#define AP_SSID             "Chaos-Light"
#define AP_PASS             "12345678"
#define MDNS_HOST           "chaos-light"
