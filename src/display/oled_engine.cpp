#include "oled_engine.h"
#include <Wire.h>
#include <WiFi.h>
#include <time.h>
#include "../../include/config.h"

static Adafruit_SSD1306 _oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

namespace OledEngine {

void begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    if (!_oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
        Serial.println("[OLED] init failed");
        return;
    }
    _oled.clearDisplay();
    _oled.setTextSize(1);
    _oled.setTextColor(SSD1306_WHITE);
    _oled.display();
}

Adafruit_SSD1306& display() { return _oled; }

void renderStatusBar() {
    _oled.clearDisplay();

    // ── Row 1: Time ─────────────────────────────────────────────────────────
    struct tm ti;
    if (getLocalTime(&ti)) {
        char buf[12];
        snprintf(buf, sizeof buf, "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
        _oled.setTextSize(2);
        _oled.setCursor(0, 0);
        _oled.print(buf);
    }

    // ── Row 1 right: WiFi RSSI bars ─────────────────────────────────────────
    int32_t rssi = WiFi.RSSI();
    uint8_t bars = 0;
    if      (rssi > -55) bars = 4;
    else if (rssi > -65) bars = 3;
    else if (rssi > -75) bars = 2;
    else if (rssi > -85) bars = 1;
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t bh = (i + 1) * 3;
        uint8_t bx = 110 + i * 5;
        uint8_t by = 14 - bh;
        if (i < bars) _oled.fillRect(bx, by, 4, bh, SSD1306_WHITE);
        else          _oled.drawRect(bx, by, 4, bh, SSD1306_WHITE);
    }

    // ── Row 2: Temp + Humidity ───────────────────────────────────────────────
    _oled.setTextSize(1);
    _oled.setCursor(0, 18);
    if (g_sensor.valid) {
        char buf[32];
        snprintf(buf, sizeof buf, "%.1fC  %.0f%%  %.0fhPa",
                 g_sensor.temperature, g_sensor.humidity, g_sensor.pressure);
        _oled.print(buf);
    } else {
        _oled.print("Sensor init...");
    }

    // ── Row 3: Date ──────────────────────────────────────────────────────────
    if (getLocalTime(&ti)) {
        char buf[24];
        const char* days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        snprintf(buf, sizeof buf, "%s %02d/%02d/%04d",
                 days[ti.tm_wday], ti.tm_mday, ti.tm_mon+1, ti.tm_year+1900);
        _oled.setCursor(0, 28);
        _oled.print(buf);
    }

    // ── Separator ────────────────────────────────────────────────────────────
    _oled.drawFastHLine(0, 38, OLED_WIDTH, SSD1306_WHITE);

    // ── Bottom hint (overwritten by app's renderOLED if active) ─────────────
    _oled.setCursor(0, 42);
    _oled.setTextSize(1);
    _oled.print("< fwd  dwl back");
    _oled.setCursor(0, 52);
    _oled.print("hold> drawer  BB=QS");

    _oled.display();
}

void drawHint(const char* hint) {
    _oled.setCursor(0, 42);
    _oled.fillRect(0, 40, OLED_WIDTH, 24, SSD1306_BLACK);
    _oled.setTextSize(1);
    _oled.print(hint);
    _oled.display();
}

void showCentered(const char* line1, const char* line2) {
    _oled.clearDisplay();
    _oled.setTextSize(1);
    int16_t y = line2 ? 20 : 28;
    _oled.setCursor((OLED_WIDTH - strlen(line1) * 6) / 2, y);
    _oled.print(line1);
    if (line2) {
        _oled.setCursor((OLED_WIDTH - strlen(line2) * 6) / 2, y + 12);
        _oled.print(line2);
    }
    _oled.display();
}

} // namespace OledEngine
