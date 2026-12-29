#pragma once
#include <Arduino.h>

// ====================================================================
// DeskHUD C3 - Default Hardware & Firmware Configuration
// ====================================================================
// Safe defaults for ESP32-C3 SuperMini / DevKitM-1 (non-strapping pins).
// All pins & OLED driver can also be changed at runtime via Serial
// (`PIN ...`) or the built-in Web Config portal without reflashing.

#define DEFAULT_OLED_SDA        3
#define DEFAULT_OLED_SCL        4
#define DEFAULT_TOUCH_PIN       6     // TTP223 capacitive touch (active HIGH)
#define DEFAULT_BTN_PIN         7     // Tactile pushbutton (wired to GND, INPUT_PULLUP)
#define FALLBACK_BOOT_BTN_PIN   9     // Onboard BOOT button on most C3 Mini boards
#define ONBOARD_LED_PIN         8     // Onboard LED on ESP32-C3 SuperMini (active LOW)

#define DEFAULT_OLED_IS_SH1106  false // false = SSD1306 (0.96"), true = SH1106 (1.3")
#define OLED_I2C_ADDR           0x3C

// Timing & Interaction Thresholds (ms)
#define TOUCH_DEBOUNCE_MS       35
#define TOUCH_DOUBLE_TAP_MS     340
#define TOUCH_HOLD_MS           550

#define BTN_DEBOUNCE_MS         30
#define BTN_DOUBLE_CLICK_MS     340
#define BTN_LONG_PRESS_MS       750

// Network & Transport
#define UDP_LISTEN_PORT         4210
#define SERIAL_BAUD             115200
#define MDNS_HOSTNAME           "deskhud"
#define AP_SSID                 "DeskHUD-C3-Setup"

// Display & Animation Timing
#define TARGET_FPS              30
#define FRAME_INTERVAL_MS       (1000 / TARGET_FPS)
#define TOAST_DURATION_MS       4200
#define OSD_DURATION_MS         1400
#define PAGE_TRANSITION_MS      220
#define DEFAULT_IDLE_SAVR_SEC   90    // Auto-enter screensaver after 90s idle (0 = off)
#define BURN_IN_SHIFT_SEC       30    // Subtle 1px shift in screensaver every 30s

// HUD Pages
enum HudPage : uint8_t {
  PAGE_MEDIA = 0,
  PAGE_VITALS,
  PAGE_NETWORK,
  PAGE_NOTIFS,
  PAGE_POMODORO,
  PAGE_ACTIONS,
  PAGE_CLOCK,
  PAGE_COUNT
};

// Screensaver Modes
enum SaverMode : uint8_t {
  SAVER_CYBER_CAT = 0,
  SAVER_3D_POLY,
  SAVER_SYNTHWAVE,
  SAVER_LIFE_BOIDS,
  SAVER_MORPH_CLOCK,
  SAVER_MATRIX_RAIN,
  SAVER_COUNT
};

// Quick Actions (synced/executed by PC daemon)
enum QuickActionId : uint8_t {
  ACT_MIC_MUTE = 0,
  ACT_AUDIO_SWITCH,
  ACT_PLAY_PAUSE,
  ACT_LOCK_PC,
  ACT_SCREENSHOT,
  ACT_CUSTOM_CMD,
  ACT_COUNT
};
