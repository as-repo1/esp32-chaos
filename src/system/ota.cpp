#include "ota.h"
#include <ArduinoOTA.h>
#include "../../include/config.h"

namespace OTA {

void begin() {
    ArduinoOTA.setHostname("nanodeck");
    ArduinoOTA.setPassword("nanodeck-ota");

    ArduinoOTA.onStart([]() {
        Serial.println("[OTA] start");
    });
    ArduinoOTA.onEnd([]() {
        Serial.println("[OTA] done — rebooting");
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("[OTA] %u%%\n", progress / (total / 100));
    });
    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("[OTA] error: %u\n", error);
    });

    ArduinoOTA.begin();
}

void handle() { ArduinoOTA.handle(); }

} // namespace OTA
