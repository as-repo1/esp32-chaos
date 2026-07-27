#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ==========================================
// 🔌 HARDWARE PIN DEFINITIONS
// ==========================================

// OLED SSD1306 Display (I2C)
#define OLED_SDA_PIN    21
#define OLED_SCL_PIN    22
#define OLED_I2C_ADDR   0x3C
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64

// BMP180 / BMP280 Sensor (I2C)
#define BMP_SDA_PIN     21
#define BMP_SCL_PIN     22

// DHT11 Sensor (Digital IO)
#define DHT_PIN         4
#define DHT_TYPE        DHT11

// TFT ST7735 Display (SPI)
#define TFT_CS_PIN      15
#define TFT_DC_PIN      16
#define TFT_RST_PIN     17
#define TFT_MOSI_PIN    13
#define TFT_SCLK_PIN    14
#define TFT_WIDTH       128
#define TFT_HEIGHT      160
#define TFT_INIT_TAB    INITR_BLACKTAB
#define TFT_ROTATION    2              // 0 = 0deg, 1 = 90deg, 2 = 180deg, 3 = 270deg

// Input Switches
#define MECH_SWITCH_1_PIN 25    // Left Switch
#define MECH_SWITCH_2_PIN 26    // Right Switch

// Optional Pins
#define BUZZER_PIN      -1      // Set to GPIO if a buzzer is added later

// ==========================================
// 🌐 WIFI & NETWORK CONFIGURATION
// ==========================================
#define DEFAULT_WIFI_SSID     "Airtel_a204"
#define DEFAULT_WIFI_PASS     "rahulkhanki"
#define AP_SSID               "ChaosArcade-AP"
#define AP_PASS               "12345678"
#define NTP_SERVER_1          "pool.ntp.org"
#define GMT_OFFSET_SEC        19800 // GMT+5:30 (adjust to timezone)
#define DAYLIGHT_OFFSET_SEC   0

// ==========================================
// 🎮 GAME TIMING CONFIGURATION
// ==========================================
#define GAME_TICK_MS          33    // ~30 FPS for game loop
#define HUD_TICK_MS           100   // 10 FPS for OLED HUD
#define INPUT_REPEAT_MS       150   // Auto-repeat delay when holding a button
#define INPUT_DEBOUNCE_MS     20    // Fast debounce for gaming

#endif // CONFIG_H
