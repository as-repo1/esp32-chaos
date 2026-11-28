#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "input_manager.h"
#include "sensors.h"
#include "pomodoro_timer.h"
#include "workstation_manager.h"
#include "display_tft.h"
#include "display_oled.h"
#include "web_dashboard.h"
#include "theme.h"

// ==========================================
// ⬛ GLOBAL INSTANCES
// ==========================================
WorkstationInputManager inputManager;
WorkstationSensorManager sensorManager;
WorkstationManager stationManager;
ThemeManager themeManager;
PomodoroEngine pomoEngine;
TFTWorkstationDisplay tftDisplay;
OLEDTelemetryBanner oledDisplay;
WebDashboard webDashboard(80);

String networkIP = "STANDALONE";
unsigned long lastTftTick = 0;
unsigned long lastOledTick = 0;

void setupWiFi() {
    Serial.println(F("[WIFI] Connecting to network..."));
    WiFi.mode(WIFI_STA);
    WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 5000) {
        delay(100);
    }

    if (WiFi.status() == WL_CONNECTED) {
        networkIP = WiFi.localIP().toString();
        Serial.print(F("[WIFI] Connected! Local IP: "));
        Serial.println(networkIP);
    } else {
        Serial.println(F("[WIFI] Connection Failed. Initializing AP Failsafe Mode."));
        WiFi.mode(WIFI_AP);
        WiFi.softAP(AP_SSID, AP_PASS);
        networkIP = WiFi.softAPIP().toString();
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println(F("===================================="));
    Serial.println(F("⬛ NOTHING OS WORKSTATION BOOTING..."));
    Serial.println(F("===================================="));

    inputManager.begin(MECH_SWITCH_1_PIN, MECH_SWITCH_2_PIN);

    // Initialize custom hardware SPI & primary TFT Screen
    tftDisplay.begin();
    
    // Initialize shared I2C & OLED secondary monitor
    if (!oledDisplay.begin()) {
        Serial.println(F("[WARNING] OLED initialization failed on I2C. Check wiring."));
    }

    sensorManager.begin();
    pomoEngine.init();
    stationManager.init();

    setupWiFi();
    webDashboard.begin();

    // Give splash screen a short moment to shine
    delay(1200);
    stationManager.forceRedraw();
    Serial.println(F("[SYSTEM] Nothing Station Ready."));
}

void loop() {
    unsigned long currentMs = millis();

    // 1. Instantaneous Switch Sampling & Gesture Handling
    InputEvent ev = inputManager.update();
    stationManager.handleInput(ev);

    // 2. Poll Environmental Climate Telemetry & Pomodoro Ticks
    sensorManager.update();
    pomoEngine.update();

    // If Pomodoro changes time or fires alert, request TFT frame refresh
    static unsigned long lastPomoSec = 9999;
    if (pomoEngine.isRunning() && pomoEngine.getRemainingSeconds() != lastPomoSec) {
        lastPomoSec = pomoEngine.getRemainingSeconds();
        if (stationManager.getMode() == MODE_FOCUS) {
            stationManager.forceRedraw();
        }
    }

    // 3. Primary TFT Workstation Viewport Refresh (20 FPS target)
    if (currentMs - lastTftTick >= UI_TFT_TICK_MS) {
        lastTftTick = currentMs;
        tftDisplay.render(stationManager, sensorManager, pomoEngine, inputManager, networkIP);
    }

    // 4. Secondary OLED Telemetry Banner Refresh (4 FPS target)
    if (currentMs - lastOledTick >= UI_OLED_TICK_MS) {
        lastOledTick = currentMs;
        oledDisplay.renderTelemetry(stationManager, sensorManager, pomoEngine, networkIP);
    }
}
