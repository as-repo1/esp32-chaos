#ifndef WEB_DASHBOARD_H
#define WEB_DASHBOARD_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include "highscore.h"

class WebDashboard {
private:
    AsyncWebServer server;

public:
    WebDashboard(int port) : server(port) {}

    void begin() {
        server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
            String html = "<html><head><title>Chaos Arcade</title></head><body style='background:#111;color:#0f0;font-family:monospace;'>";
            html += "<h1>🕹️ CHAOS ARCADE HIGH SCORES</h1>";
            html += "<p>TETRIS: " + String(highScores.getHighScore("TETRIS")) + "</p>";
            html += "<p>DINO RUN: " + String(highScores.getHighScore("DINO RUN")) + "</p>";
            html += "</body></html>";
            request->send(200, "text/html", html);
        });

        server.on("/api/scores", HTTP_GET, [](AsyncWebServerRequest *request){
            String json = "{\"tetris\":" + String(highScores.getHighScore("TETRIS")) + 
                          ",\"dino\":" + String(highScores.getHighScore("DINO RUN")) + "}";
            request->send(200, "application/json", json);
        });

        server.begin();
    }
};

extern WebDashboard webDashboard;

#endif // WEB_DASHBOARD_H
