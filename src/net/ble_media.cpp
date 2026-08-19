#include "ble_media.h"
#include <Arduino.h>

static BleKeyboard _bleKeyboard("NanoDeck Remote", "NanoDeck", 100);
static bool _bleStarted = false;

namespace BleMedia {

void begin() {
    if (!_bleStarted) {
        _bleKeyboard.begin();
        _bleStarted = true;
        Serial.println("[BLE] NanoDeck Remote advertising started");
    }
}

bool isConnected() {
    return _bleStarted && _bleKeyboard.isConnected();
}

void playPause() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_PLAY_PAUSE);
        Serial.println("[BLE] Sent Play/Pause");
    }
}

void nextTrack() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_NEXT_TRACK);
        Serial.println("[BLE] Sent Next Track");
    }
}

void prevTrack() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_PREVIOUS_TRACK);
        Serial.println("[BLE] Sent Previous Track");
    }
}

void volumeUp() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_VOLUME_UP);
        Serial.println("[BLE] Sent Volume Up");
    }
}

void volumeDown() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_VOLUME_DOWN);
        Serial.println("[BLE] Sent Volume Down");
    }
}

void mute() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_MUTE);
        Serial.println("[BLE] Sent Mute");
    }
}

void stop() {
    if (isConnected()) {
        _bleKeyboard.write(KEY_MEDIA_STOP);
        Serial.println("[BLE] Sent Stop");
    }
}

} // namespace BleMedia
