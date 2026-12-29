#pragma once
#include <BleKeyboard.h>

namespace BleMedia {
    void begin();
    bool isConnected();
    void playPause();
    void nextTrack();
    void prevTrack();
    void volumeUp();
    void volumeDown();
    void mute();
    void stop();
}
