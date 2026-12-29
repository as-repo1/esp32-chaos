#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <Wire.h>
#include <time.h>
#include <qrcode.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Adafruit_SSD1306.h>
#include "esp32-hal-rmt.h"

// ====================================================================
// CHAOS LIGHT — CONFIGURATION & DEFAULTS (ESP32-C3 & ESP32-WROOM)
// ====================================================================

#define MAX_LEDS            300
#define DEFAULT_LED_COUNT   59
#define DEFAULT_MAX_MA      750
#define DEFAULT_COLOR_ORDER "GRB"
#define DEFAULT_TOUCH_EN    false

#ifdef CONFIG_IDF_TARGET_ESP32C3
#define MAX_GPIO_PIN        21
#define DEFAULT_LED_PIN     2
#define OLED_SDA_PIN        3
#define OLED_SCL_PIN        4
#define JOY_X_PIN           0
#define JOY_Y_PIN           1
#define JOY_SW_PIN          5
#define BTN2_PIN            -1
#define DEFAULT_TOUCH_PIN   6
#define DEFAULT_INPUT_MODE  0
#define ENABLE_BAT_MON      1
#define BAT_ADC_PIN         0
#else
// ESP32-WROOM-32 defaults: LED on D18, OLED on D21/D22, Buttons on D4 & D23
#define MAX_GPIO_PIN        39
#define DEFAULT_LED_PIN     18
#define OLED_SDA_PIN        21
#define OLED_SCL_PIN        22
#define JOY_X_PIN           32
#define JOY_Y_PIN           33
#define JOY_SW_PIN          4
#define BTN2_PIN            23
#define DEFAULT_TOUCH_PIN   27
#define DEFAULT_INPUT_MODE  1
#define ENABLE_BAT_MON      0
#define BAT_ADC_PIN         -1
#endif

#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_NUM_PAGES      7

#define NUM_SCENES          32
#define NUM_PRESETS         8

#define UDP_WLED_PORT       21324
#define UDP_DDP_PORT        4048
#define WS_PORT             81

#define DEFAULT_TZ_OFFSET   19800  // IST (UTC+5:30)

// Multi-Wi-Fi Station Defaults (override in gitignored credentials.h)
#if __has_include("credentials.h")
#include "credentials.h"
#else
static const char* const DEFAULT_SSIDS[] = { "YOUR_WIFI_SSID" };
static const char* const DEFAULT_PASSWORDS[] = { "YOUR_WIFI_PASSWORD" };
static const int NUM_DEFAULT_WIFI = 1;
#endif

// Fallback SoftAP
#define AP_SSID             "Chaos-Light"
#define AP_PASS             "12345678"
#define MDNS_HOST           "chaos-light"
