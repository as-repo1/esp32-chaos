#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "input_manager.h"
#include "display_tft.h"
#include "display_oled.h"
#include "sensors.h"
#include "highscore.h"
#include "web_dashboard.h"

#include "game_engine.h"
#include "game_tetris.h"
#include "game_dino.h"

// Globals
GameInputManager inputMgr;
GameTFTDisplay tftDisplay;
GameOLEDDisplay oledDisplay;
GameSensorManager sensorManager;
HighScoreManager highScores;
ChaosGameEngine gameEngine;
WebDashboard webDashboard(80);

void setupWiFi() {
    Serial.println(F("Connecting to WiFi..."));
    WiFi.mode(WIFI_STA);
    WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 5000) {
        delay(100);
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print(F("WiFi Connected: "));
        Serial.println(WiFi.localIP());
    } else {
        Serial.println(F("WiFi Failed. Starting AP Mode."));
        WiFi.mode(WIFI_AP);
        WiFi.softAP(AP_SSID, AP_PASS);
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println(F("===================================="));
    Serial.println(F("🎮 CHAOS ARCADE INITIALIZING..."));
    Serial.println(F("===================================="));

    inputMgr.begin(MECH_SWITCH_1_PIN, MECH_SWITCH_2_PIN);
    
    tftDisplay.begin();
    if (!oledDisplay.begin()) {
        Serial.println(F("OLED Init failed! Check wiring."));
    }

    sensorManager.begin();
    highScores.begin();
    
    setupWiFi();
    webDashboard.begin();

    gameEngine.begin(); // Shows menu
    Serial.println(F("Ready to play!"));
}

void loop() {
    InputState input = inputMgr.update();
    
    // Check if combo pressed to launch game from menu
    if (gameEngine.getState() == STATE_MENU && input == INPUT_COMBO_PRESSED) {
        int selected = gameEngine.getSelectedGameIndex();
        if (selected == 0) {
            gameEngine.setActiveGame(new GameTetris());
        } else if (selected == 1) {
            gameEngine.setActiveGame(new GameDino());
        }
    }
    
    // Check for high score save on game over
    static EngineState lastState = STATE_MENU;
    EngineState currentState = gameEngine.getState();
    
    // State transition logic (mainly catching Game Over edge)
    if (lastState == STATE_PLAYING && currentState == STATE_GAME_OVER) {
        // Just died, maybe save score? (Handled inside the game logic, but we can do it here if we want)
    }
    
    lastState = currentState;

    gameEngine.update(input);
}
