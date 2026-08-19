#pragma once
#include <Adafruit_SSD1306.h>
#include "../../include/config.h"

namespace OledEngine {
    void begin();
    Adafruit_SSD1306& display();
    // Draws the always-on status bar (time, WiFi, temp)
    void renderStatusBar();
    // Helper: draw text + button hint bar at bottom
    void drawHint(const char* hint);
    void showCentered(const char* line1, const char* line2 = nullptr);
}
