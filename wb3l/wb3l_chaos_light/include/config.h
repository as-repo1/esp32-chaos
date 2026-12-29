#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <time.h>
#include "BekenNeoPixel.h"

#define Adafruit_NeoPixel BekenNeoPixel

// ====================================================================
// CHAOS LIGHT LITE (NO OLED) — WB3L (BK7231T / LibreTiny)
// ====================================================================

#define MAX_LEDS            60
#define DEFAULT_LED_COUNT   59
#define DEFAULT_MAX_MA      750

#define MAX_GPIO_PIN        26
#define DEFAULT_LED_PIN     16  // P16 (SPI MOSI — hardware-timed WS2812B)
#define BTN1_PIN            8   // P8  (Left Push Button -> GND)
#define BTN2_PIN            9   // P9  (Right Push Button -> GND)
#define DEFAULT_INPUT_MODE  1   // 1 = Dual Push Buttons

#define NUM_SCENES          32
#define NUM_PRESETS         6

#define UDP_WLED_PORT       21324
#define UDP_DDP_PORT        4048
#define WS_PORT             81

#define DEFAULT_TZ_OFFSET   19800  // IST (UTC+5:30)

// Wi-Fi Station Defaults (override in gitignored credentials.h)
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
