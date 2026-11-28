#pragma once
#include "config.h"

// ====================================================================
// SENSOR HUB & ACTUATORS ENGINE — LUMIOS MVP-V2
// High-Performance Interrupt Sonar, Air-Fader Dimmer, Radar Sweep
// ====================================================================

#define SERVO_FREQ       50    // 50 Hz PWM standard for hobby servos
#define SERVO_RES_BITS   14    // 14-bit resolution (0..16383 ticks over 20ms)
#define SERVO_MIN_DUTY   410   // 0.5ms (0 deg)
#define SERVO_MAX_DUTY   1966  // 2.4ms (180 deg)

// --------------------------------------------------------------------
// NON-BLOCKING ECHO INTERRUPT STATE
// --------------------------------------------------------------------
static volatile unsigned long echoStartMicros = 0;
static volatile unsigned long echoDurationMicros = 0;
static volatile bool newEchoAvailable = false;

void IRAM_ATTR echoPinISR() {
  if (digitalRead(HC_ECHO_PIN) == HIGH) {
    echoStartMicros = micros();
  } else {
    if (echoStartMicros > 0) {
      echoDurationMicros = micros() - echoStartMicros;
      newEchoAvailable = true;
      echoStartMicros = 0;
    }
  }
}

// --------------------------------------------------------------------
// ANTI-JITTER SERVO ACTUATOR DRIVER & RADAR SCANNER
// Automatically cuts holding PWM after 350ms to eliminate buzz & heat
// --------------------------------------------------------------------
static unsigned long servoRestTime = 0;
static bool servoEnergized = false;
static int lastTargetAngle = -1;
static int radarSweepAngle = 15;
static int radarSweepDir = 5;

inline void setServoAngle(int deg) {
  if (SERVO_PIN < 0) return;
  int target = constrain(deg, 0, 180);
  servoAngle = target;
  if (target != lastTargetAngle) {
    lastTargetAngle = target;
    uint32_t duty = map(target, 0, 180, SERVO_MIN_DUTY, SERVO_MAX_DUTY);
    ledcWrite(SERVO_PIN, duty);
    servoEnergized = true;
    servoRestTime = millis() + 350; // Allow 350ms to reach mechanical position
  }
}

inline void setupServo() {
  if (!serviceServo || SERVO_PIN < 0) return;
  ledcAttach(SERVO_PIN, SERVO_FREQ, SERVO_RES_BITS);
  setServoAngle(90);
  Serial.printf("[SERVO v2] Anti-Jitter Driver on GPIO %d (50Hz 14-bit)\n", SERVO_PIN);
}

inline void updateServo(unsigned long now) {
  if (!serviceServo) return;

  // Anti-jitter: mute PWM when resting at target angle to stop buzzing
  if (servoEnergized && (now >= servoRestTime) && (servoMode != SERVO_MODE_RADAR_SWEEP)) {
    ledcWrite(SERVO_PIN, 0); // Relax H-bridge
    servoEnergized = false;
  }

  static unsigned long lastServoUpdate = 0;
  if (now - lastServoUpdate < 50) return;
  lastServoUpdate = now;

  switch (servoMode) {
    case SERVO_MODE_VOLUME: {
      int target = 0;
      if (mediaDur > 0) {
        target = map(mediaPos, 0, mediaDur, 0, 180);
      } else {
        target = map(brightness, 0, 255, 0, 180);
      }
      setServoAngle(target);
      break;
    }
    case SERVO_MODE_RADAR_SWEEP: {
      // Continuous radar sweep 15° <-> 165°
      radarSweepAngle += radarSweepDir;
      if (radarSweepAngle >= 165) {
        radarSweepAngle = 165;
        radarSweepDir = -5;
      } else if (radarSweepAngle <= 15) {
        radarSweepAngle = 15;
        radarSweepDir = 5;
      }
      setServoAngle(radarSweepAngle);
      break;
    }
    case SERVO_MODE_PROXIMITY: {
      // Target Follower: points forward when hand approaches, rests at 90°
      if (sonarDistanceCm < 60.0f) {
        int a = map((int)sonarDistanceCm, 5, 60, 175, 10);
        setServoAngle(constrain(a, 0, 180));
      } else {
        setServoAngle(90);
      }
      break;
    }
    case SERVO_MODE_MANUAL:
    default:
      setServoAngle(servoAngle);
      break;
  }
}

// --------------------------------------------------------------------
// SMART PRESENCE RADAR & DISPLAY SLEEP TIMER
// --------------------------------------------------------------------
extern unsigned long lastPresenceTime;
extern bool displayDimmed;

inline void registerPresence(unsigned long now) {
  lastPresenceTime = now;
  deskPresenceDetected = true;
  if (displayDimmed) {
    displayDimmed = false;
    u8g2.setContrast(oledContrast);
    if (presenceWakeEnabled && !powerOn) {
      powerOn = true;
      applyCurrentLighting(true);
      soundPlaySelect();
      triggerOSD("WELCOME BACK", 1200);
    }
  }
}

// --------------------------------------------------------------------
// SENSORS INITIALIZATION & RUNTIME SAMPLERS
// --------------------------------------------------------------------
inline void setupSensors() {
  if (HC_TRIG_PIN >= 0 && HC_ECHO_PIN >= 0) {
    pinMode(HC_TRIG_PIN, OUTPUT);
    digitalWrite(HC_TRIG_PIN, LOW);
    pinMode(HC_ECHO_PIN, INPUT);
    attachInterrupt(digitalPinToInterrupt(HC_ECHO_PIN), echoPinISR, CHANGE);
  }
  setupServo();
  Serial.printf("[SENSORS v2] Interrupt Sonar Radar (Trig=IO%d, Echo=IO%d), Servo (IO%d)\n",
                HC_TRIG_PIN, HC_ECHO_PIN, SERVO_PIN);
}

inline void updateSensorsLoop() {
  if (!serviceSensors) return;
  unsigned long now = millis();

  // 1. NON-BLOCKING ULTRASONIC HC-SR04 & RADAR ENGINE (Every 75ms)
  if (hwProfile.hasSonar) {
    static unsigned long lastTriggerTime = 0;
    static bool triggerSent = false;

    if (now - lastTriggerTime >= 75) {
      lastTriggerTime = now;

      // Send 10us trigger pulse (0.01ms non-blocking)
      digitalWrite(HC_TRIG_PIN, LOW);
      delayMicroseconds(2);
      digitalWrite(HC_TRIG_PIN, HIGH);
      delayMicroseconds(10);
      digitalWrite(HC_TRIG_PIN, LOW);
      triggerSent = true;
    }

    // Timeout watchdog: if 40ms passed since trigger and no echo returned
    if (triggerSent && (now - lastTriggerTime > 40) && !newEchoAvailable) {
      triggerSent = false;
      echoStartMicros = 0;
      sonarDistanceCm = 999.0f; // Reset to out-of-range cleanly
    }

    // Check if hardware ISR captured an echo
    if (newEchoAvailable) {
      newEchoAvailable = false;
      triggerSent = false;
      float d = (float)echoDurationMicros / 58.2f;
      if (d >= 2.0f && d <= 320.0f) {
        sonarDistanceCm = (sonarDistanceCm * 0.55f) + (d * 0.45f);
        if (sonarDistanceCm <= (float)presenceDistanceCm) {
          registerPresence(now);
        }
      } else {
        sonarDistanceCm = 999.0f;
      }

      // --- AIR-FADER TOUCHLESS DIMMER & VOLUME CONTROLLER ---
      if (airFaderMode == 1) {
        // Brightness Air-Fader: hand elevation (5cm to 35cm) maps directly to brightness 5% - 100%
        if (sonarDistanceCm >= 4.0f && sonarDistanceCm <= 38.0f) {
          registerPresence(now);
          int targetBri = map(constrain((int)sonarDistanceCm, 5, 35), 5, 35, 12, 255);
          if (abs(targetBri - (int)brightness) >= 4) {
            brightness = (uint8_t)targetBri;
            if (!powerOn) powerOn = true;
            applyCurrentLighting(true);
            static unsigned long lastAirBriTick = 0;
            if (now - lastAirBriTick > 180) {
              lastAirBriTick = now;
              soundPlayTick();
              triggerOSD("AIR BRI: " + String(map(brightness, 0, 255, 0, 100)) + "%", 600);
            }
          }
        }
      } else if (airFaderMode == 2) {
        // Volume Air-Fader: moving hand up/down adjusts media volume via BLE
        if (sonarDistanceCm >= 4.0f && sonarDistanceCm <= 38.0f) {
          registerPresence(now);
          static float lastVolDist = -1.0f;
          static unsigned long lastVolStepTime = 0;
          if (lastVolDist < 0) {
            lastVolDist = sonarDistanceCm;
          } else if (now - lastVolStepTime > 260) {
            float delta = sonarDistanceCm - lastVolDist;
            if (delta > 3.0f) {
              // Hand raised -> Volume Up
              sendBleMediaKey(KEY_MEDIA_VOLUME_UP);
              soundPlayTick();
              triggerOSD("AIR VOL ▲", 500);
              lastVolDist = sonarDistanceCm;
              lastVolStepTime = now;
            } else if (delta < -3.0f) {
              // Hand lowered -> Volume Down
              sendBleMediaKey(KEY_MEDIA_VOLUME_DOWN);
              soundPlayTick();
              triggerOSD("AIR VOL ▼", 500);
              lastVolDist = sonarDistanceCm;
              lastVolStepTime = now;
            }
          }
        }
      } else if (gestureControlEnabled) {
        // --- STANDARD GESTURE ENGINE 2.0 (Wave vs Hover) ---
        static unsigned long handStart = 0;
        static bool hoverDone = false;
        static unsigned long lastWaveTime = 0;
        bool handPresent = (sonarDistanceCm >= 3.0f && sonarDistanceCm <= 18.0f);

        if (handPresent) {
          registerPresence(now);
          if (handStart == 0) {
            handStart = now;
            hoverDone = false;
          } else if (!hoverDone && (now - handStart > 700)) {
            // Hand Hover (>700ms) -> Toggle Play/Pause
            hoverDone = true;
            sendBleMediaKey(KEY_MEDIA_PLAY_PAUSE);
            mediaPlaying = !mediaPlaying;
            soundPlaySelect();
            triggerOSD("GESTURE: PLAY/PAUSE", 1000);
            Serial.println("[GESTURE] Hover detected -> Play/Pause");
          }
        } else {
          if (handStart > 0 && !hoverDone) {
            unsigned long dwell = now - handStart;
            if (dwell >= 60 && dwell <= 550) {
              // Check for Double Wave vs Single Wave
              if (now - lastWaveTime < 750) {
                // Double Wave -> Previous Track
                sendBleMediaKey(KEY_MEDIA_PREVIOUS_TRACK);
                soundPlayModeSwitch();
                triggerOSD("GESTURE: PREV ◄◄", 1000);
                Serial.println("[GESTURE] Double-wave detected -> Prev Track");
                lastWaveTime = 0;
              } else {
                // Single Wave -> Next Track
                sendBleMediaKey(KEY_MEDIA_NEXT_TRACK);
                soundPlayTick();
                triggerOSD("GESTURE: NEXT ►►", 1000);
                Serial.println("[GESTURE] Wave detected -> Next Track");
                lastWaveTime = now;
              }
            }
          }
          handStart = 0;
          hoverDone = false;
        }
      }
    }
  }

  // 2. SMART DESK RADAR AUTO-DIM / ECO-SLEEP CHECK (Every 2000ms)
  if (hwProfile.hasSonar) {
    static unsigned long lastDimCheck = 0;
    if (now - lastDimCheck >= 2000) {
      lastDimCheck = now;
      if (now - lastPresenceTime > 60000) {
        deskPresenceDetected = false;
        if (!displayDimmed) {
          displayDimmed = true;
          u8g2.setContrast(20); // Eco auto-dim to prevent OLED burn-in
        }
      }
    }
  }

  // 3. SERVO UPDATE
  if (hwProfile.hasServo) {
    updateServo(now);
  }
}
