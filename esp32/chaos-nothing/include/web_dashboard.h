#ifndef WEB_DASHBOARD_H
#define WEB_DASHBOARD_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <WiFi.h>
#include "config.h"
#include "workstation_manager.h"
#include "sensors.h"
#include "pomodoro_timer.h"
#include "input_manager.h"
#include "theme.h"

extern WorkstationInputManager inputManager;

class WebDashboard {
private:
    AsyncWebServer server;

public:
    WebDashboard(int port) : server(port) {}

    void begin() {
        if (!LittleFS.begin()) {
            Serial.println(F("[WARNING] LittleFS mount failed in WebDashboard."));
        }

        // Serve Static Nothing OS Index HTML
        server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
            if (LittleFS.exists("/index.html")) {
                request->send(LittleFS, "/index.html", "text/html");
            } else {
                request->send(404, "text/plain", "Nothing OS Station: index.html not found in LittleFS. Run 'pio run -t uploadfs'.");
            }
        });

        // Real-time Telemetry API
        server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *request){
            char upBuf[32];
            stationManager.getUptimeFormatted(upBuf, sizeof(upBuf));

            char timeBuf[16];
            pomoEngine.getFormattedTime(timeBuf, sizeof(timeBuf));

            ThemePalette pal = themeManager.getPalette();

            String json = "{";
            json += "\"temperature\":" + String(sensorManager.getTemperature(), 1) + ",";
            json += "\"temp_unit\":\"" + String(sensorManager.getTempUnit()) + "\",";
            json += "\"humidity\":" + String(sensorManager.getHumidity(), 0) + ",";
            json += "\"pressure\":" + String(sensorManager.getPressureHPa(), 0) + ",";
            json += "\"forecast\":\"" + String(sensorManager.getForecastString()) + "\",";
            json += "\"mode\":\"" + String(stationManager.getModeTitle()) + "\",";
            json += "\"pomo_state\":\"" + String(pomoEngine.getStateLabel()) + "\",";
            json += "\"pomo_time\":\"" + String(timeBuf) + "\",";
            json += "\"pomo_progress\":" + String(pomoEngine.getProgressRatio(), 2) + ",";
            json += "\"sessions\":" + String(pomoEngine.getCompletedSessions()) + ",";
            json += "\"uptime\":\"" + String(upBuf) + "\",";
            json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
            json += "\"ram_kb\":" + String(ESP.getFreeHeap() / 1024) + ",";
            json += "\"keypresses\":" + String(inputManager.getTotalKeyPresses()) + ",";
            json += "\"theme_name\":\"" + String(pal.name) + "\",";
            json += "\"theme_class\":\"" + String(pal.css_class) + "\"";
            json += "}";

            request->send(200, "application/json", json);
        });

        // Interactive Remote Control Action Router
        server.on("/api/action", HTTP_GET, [](AsyncWebServerRequest *request){
            if (request->hasParam("cmd")) {
                String cmd = request->getParam("cmd")->value();
                if (cmd == "toggle_pomo") {
                    pomoEngine.startPause();
                } else if (cmd == "reset_pomo") {
                    pomoEngine.reset();
                } else if (cmd == "toggle_units") {
                    sensorManager.toggleUnits();
                } else if (cmd == "cycle_mode") {
                    stationManager.handleInput(EVENT_LEFT_TAP);
                } else if (cmd == "set_theme_nothing") {
                    themeManager.setTheme(THEME_NOTHING);
                } else if (cmd == "set_theme_nord") {
                    themeManager.setTheme(THEME_DARK_NORD);
                } else if (cmd == "set_theme_retro") {
                    themeManager.setTheme(THEME_RETRO);
                } else if (cmd == "cycle_theme") {
                    themeManager.cycleTheme();
                }
                stationManager.forceRedraw();
                request->send(200, "text/plain", "Action executed: " + cmd);
            } else {
                request->send(400, "text/plain", "Missing cmd parameter");
            }
        });

        server.begin();
    }
};

extern WebDashboard webDashboard;

#endif // WEB_DASHBOARD_H
