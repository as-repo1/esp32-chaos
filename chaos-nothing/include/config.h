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

// TFT ST7735 Display (SPI - Custom MOSI/SCK pins!)
#define TFT_CS_PIN      15
#define TFT_DC_PIN      16
#define TFT_RST_PIN     17
#define TFT_MOSI_PIN    13
#define TFT_SCLK_PIN    14
#define TFT_WIDTH       128
#define TFT_HEIGHT      160
#define TFT_INIT_TAB    INITR_BLACKTAB
#define TFT_ROTATION    2              // 2 = Standard upright orientation

// Input Mechanical Switches
#define MECH_SWITCH_1_PIN 25    // Left Switch (Mode Selector)
#define MECH_SWITCH_2_PIN 26    // Right Switch (Action / Interact)

// Optional Pins
#define BUZZER_PIN      -1      // Disabled

// ==========================================
// ⬛ NOTHING OS DESIGN COLOR PALETTE (RGB565)
// ==========================================
#define NOTHING_BLACK    0x0000 // Deep high-contrast background
#define NOTHING_WHITE    0xFFFF // Crisp main text and primary card borders
#define NOTHING_RED      0xF800 // Signature Nothing Crimson Red for active badges & alerts
#define NOTHING_GRAY     0x8410 // Slate Gray for secondary units, dot-grid lines, and timestamps
#define NOTHING_DARKGRAY 0x39E7 // Muted geometric frames
#define NOTHING_GREEN    0x07E0 // Optimal environmental telemetry state

// ==========================================
// 🌐 WIFI & NETWORK CONFIGURATION
// ==========================================
#define DEFAULT_WIFI_SSID     "Airtel_a204"
#define DEFAULT_WIFI_PASS     "rahulkhanki"
#define AP_SSID               "ChaosNothing-AP"
#define AP_PASS               "12345678"
#define NTP_SERVER_1          "pool.ntp.org"
#define GMT_OFFSET_SEC        19800 // GMT+5:30 (India Standard Time)
#define DAYLIGHT_OFFSET_SEC   0

// ==========================================
// ⏱️ WORKSTATION TIMING CONFIGURATION
// ==========================================
#define UI_TFT_TICK_MS           50    // 20 FPS primary TFT card render interval
#define UI_OLED_TICK_MS          250   // 4 FPS telemetry & Uptime clock refresh interval
#define SENSOR_POLL_MS           2000  // Sample ambient room climate every 2 seconds
#define TREND_SAMPLE_INTERVAL_MS 60000 // Record pressure/temp samples every 1 minute for trend graph
#define INPUT_DEBOUNCE_MS        25    // Mechanical switch debounce threshold
#define INPUT_HOLD_MS            600   // Long hold threshold in milliseconds

#endif // CONFIG_H
