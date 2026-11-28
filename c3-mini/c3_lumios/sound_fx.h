#pragma once
#include <Arduino.h>

#ifndef SPEAKER_PIN
#define SPEAKER_PIN 14
#endif

extern bool soundFxEnabled;

// ====================================================================
// ASYNCHRONOUS NON-BLOCKING AUDIO TONE ENGINE (LumiOS v2)
// Eliminates all delay() calls to guarantee 30+ FPS UI smoothness
// ====================================================================

struct NoteEvent {
  uint16_t freq;
  uint16_t durationMs;
};

#define SOUND_QUEUE_MAX 24
static NoteEvent soundQueue[SOUND_QUEUE_MAX];
static volatile uint8_t soundQueueHead = 0;
static volatile uint8_t soundQueueTail = 0;
static unsigned long noteEndTime = 0;
static bool notePlaying = false;

inline void soundInit() {
  if (SPEAKER_PIN < 0) return;
  pinMode(SPEAKER_PIN, OUTPUT);
  digitalWrite(SPEAKER_PIN, LOW);
}

inline void soundUpdate() {
  if (SPEAKER_PIN < 0) return;
  if (!soundFxEnabled) {
    if (notePlaying) {
      noTone(SPEAKER_PIN);
      notePlaying = false;
    }
    soundQueueHead = soundQueueTail;
    return;
  }

  unsigned long now = millis();

  if (notePlaying) {
    if (now >= noteEndTime) {
      noTone(SPEAKER_PIN);
      notePlaying = false;
    } else {
      return; // Current note is still sounding
    }
  }

  // Dequeue next note in sequence
  if (soundQueueHead != soundQueueTail) {
    NoteEvent n = soundQueue[soundQueueTail];
    soundQueueTail = (soundQueueTail + 1) % SOUND_QUEUE_MAX;
    if (n.freq > 0) {
      tone(SPEAKER_PIN, n.freq);
      notePlaying = true;
      noteEndTime = now + n.durationMs;
    } else {
      // Rest / silence between notes
      noTone(SPEAKER_PIN);
      notePlaying = true;
      noteEndTime = now + n.durationMs;
    }
  }
}

inline void soundClearQueue() {
  soundQueueHead = 0;
  soundQueueTail = 0;
  if (notePlaying) {
    noTone(SPEAKER_PIN);
    notePlaying = false;
  }
}

inline void soundEnqueue(uint16_t freq, uint16_t dur) {
  uint8_t nextHead = (soundQueueHead + 1) % SOUND_QUEUE_MAX;
  if (nextHead != soundQueueTail) {
    soundQueue[soundQueueHead] = { freq, dur };
    soundQueueHead = nextHead;
  }
}

inline void soundPlayTick() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(2400, 10);
}

inline void soundPlaySelect() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(1800, 22);
  soundEnqueue(0, 10);
  soundEnqueue(2400, 35);
}

inline void soundPlayBack() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(2200, 16);
  soundEnqueue(0, 10);
  soundEnqueue(1400, 30);
}

inline void soundPlayModeSwitch() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(880, 35);
  soundEnqueue(0, 12);
  soundEnqueue(1320, 55);
}

inline void soundPlayAlert() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(1200, 45);
  soundEnqueue(0, 20);
  soundEnqueue(1800, 55);
}

inline void soundPlaySuccess() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(1046, 40); // C6
  soundEnqueue(0, 10);
  soundEnqueue(1318, 50); // E6
  soundEnqueue(0, 10);
  soundEnqueue(1568, 70); // G6
}

inline void soundPlayError() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(350, 70);
  soundEnqueue(0, 20);
  soundEnqueue(260, 110);
}

inline void soundPlayJingle() {
  if (!soundFxEnabled) return;
  soundClearQueue();
  soundEnqueue(523, 60);  // C5
  soundEnqueue(0, 15);
  soundEnqueue(659, 60);  // E5
  soundEnqueue(0, 15);
  soundEnqueue(784, 75);  // G5
  soundEnqueue(0, 15);
  soundEnqueue(1046, 130); // C6
}
