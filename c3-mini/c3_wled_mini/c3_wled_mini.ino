#include "config.h"
#include "web_ui.h"

WebServer server(80);
Preferences prefs;

// ====================================================================
// MOTOR HARDWARE STATE
// ====================================================================
enum ControlMode {
  MODE_STEPPER = 0,
  MODE_DC      = 1
};

ControlMode currentMode = MODE_STEPPER;
int8_t motorPins[4] = { MOTOR_IN1_PIN, MOTOR_IN2_PIN, MOTOR_IN3_PIN, MOTOR_IN4_PIN };
bool pwmAttached = false;

// LED state
bool ledState = false;

// Stepper state (non-blocking)
bool halfStepMode = false;
int stepPhase = 0;
long currentPos = 0;
long remainingSteps = 0;
int moveDir = 1;
int jogDir = 0;
unsigned long stepDelayMs = 4;
unsigned long lastStepMicros = 0;
bool coilsEnergized = false;

// Auto-oscillate state
bool oscEnabled = false;
long oscStrokeSteps = 120;
long oscStepsDone = 0;
int oscDir = 1;
unsigned long oscPauseMs = 250;
unsigned long oscPauseUntilMs = 0;

// Dual DC motor state
int dcDirA = 0, dcDirB = 0;
int dcPwmA = 75, dcPwmB = 75;

// Full-step 2-phase high-torque table
const uint8_t FULL_STEP_TABLE[4][4] = {
  {1, 0, 1, 0},
  {0, 1, 1, 0},
  {0, 1, 0, 1},
  {1, 0, 0, 1}
};

// Half-step 8-phase smooth table
const uint8_t HALF_STEP_TABLE[8][4] = {
  {1, 0, 0, 0},
  {1, 0, 1, 0},
  {0, 0, 1, 0},
  {0, 1, 1, 0},
  {0, 1, 0, 0},
  {0, 1, 0, 1},
  {0, 0, 0, 1},
  {1, 0, 0, 1}
};

// ====================================================================
// GPIO & DRIVER HELPERS
// ====================================================================
void setLed(bool on) {
  ledState = on;
  digitalWrite(LED_BUILTIN_PIN, LED_ACTIVE_LOW ? !on : on);
}

void setupMotorPinsForMode(ControlMode mode) {
  if (pwmAttached) {
    for (int i = 0; i < 4; i++) {
      ledcWrite(motorPins[i], 0);
      ledcDetach(motorPins[i]);
    }
    pwmAttached = false;
  }

  for (int i = 0; i < 4; i++) {
    pinMode(motorPins[i], OUTPUT);
    digitalWrite(motorPins[i], LOW);
  }

  if (mode == MODE_DC) {
    for (int i = 0; i < 4; i++) {
      ledcAttach(motorPins[i], 20000, 8);
      ledcWrite(motorPins[i], 0);
    }
    pwmAttached = true;
  }
  currentMode = mode;
}

void releaseCoils() {
  if (currentMode == MODE_DC && pwmAttached) {
    for (int i = 0; i < 4; i++) ledcWrite(motorPins[i], 0);
  } else {
    for (int i = 0; i < 4; i++) digitalWrite(motorPins[i], LOW);
  }
  coilsEnergized = false;
}

void stopAllMotion() {
  remainingSteps = 0;
  jogDir = 0;
  oscEnabled = false;
  dcDirA = 0;
  dcDirB = 0;
  releaseCoils();
}

void applyStepperPhase() {
  coilsEnergized = true;
  if (halfStepMode) {
    for (int i = 0; i < 4; i++) {
      digitalWrite(motorPins[i], HALF_STEP_TABLE[stepPhase][i]);
    }
  } else {
    for (int i = 0; i < 4; i++) {
      digitalWrite(motorPins[i], FULL_STEP_TABLE[stepPhase][i]);
    }
  }
}

void doSingleStep(int dir) {
  int mod = halfStepMode ? 8 : 4;
  if (dir > 0) {
    stepPhase = (stepPhase + 1) % mod;
    currentPos++;
  } else {
    stepPhase = (stepPhase + mod - 1) % mod;
    currentPos--;
  }
  applyStepperPhase();
}

void applyDcChannel(int ch, int dir, int pct) {
  if (currentMode != MODE_DC) setupMotorPinsForMode(MODE_DC);
  int pA = motorPins[ch == 0 ? 0 : 2];
  int pB = motorPins[ch == 0 ? 1 : 3];
  uint32_t duty = (uint32_t)constrain(map(pct, 0, 100, 0, 255), 0, 255);

  if (dir > 0) {
    ledcWrite(pA, duty);
    ledcWrite(pB, 0);
  } else if (dir < 0) {
    ledcWrite(pA, 0);
    ledcWrite(pB, duty);
  } else {
    ledcWrite(pA, 0);
    ledcWrite(pB, 0);
  }
}

// ====================================================================
// NVS PIN PERSISTENCE
// ====================================================================
void loadPins() {
  if (prefs.begin("c3motor", true)) {
    motorPins[0] = prefs.getChar("p1", MOTOR_IN1_PIN);
    motorPins[1] = prefs.getChar("p2", MOTOR_IN2_PIN);
    motorPins[2] = prefs.getChar("p3", MOTOR_IN3_PIN);
    motorPins[3] = prefs.getChar("p4", MOTOR_IN4_PIN);
    prefs.end();
  }
}

void savePins(int p1, int p2, int p3, int p4) {
  stopAllMotion();
  // Reset old pins to input before remapping
  if (pwmAttached) {
    for (int i = 0; i < 4; i++) ledcDetach(motorPins[i]);
    pwmAttached = false;
  }
  for (int i = 0; i < 4; i++) pinMode(motorPins[i], INPUT);

  motorPins[0] = p1;
  motorPins[1] = p2;
  motorPins[2] = p3;
  motorPins[3] = p4;

  if (prefs.begin("c3motor", false)) {
    prefs.putChar("p1", motorPins[0]);
    prefs.putChar("p2", motorPins[1]);
    prefs.putChar("p3", motorPins[2]);
    prefs.putChar("p4", motorPins[3]);
    prefs.end();
  }
  setupMotorPinsForMode(currentMode);
}

// ====================================================================
// JSON STATUS & WEB HANDLERS
// ====================================================================
String buildStatusJson() {
  bool connected = (WiFi.status() == WL_CONNECTED);
  String ipStr = connected ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  String ssidStr = connected ? WiFi.SSID() : String(AP_SSID);

  String json = "{";
  json += "\"ip\":\"" + ipStr + "\",";
  json += "\"ssid\":\"" + ssidStr + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"mode\":\"" + String(currentMode == MODE_STEPPER ? "stepper" : "dc") + "\",";
  json += "\"pos\":" + String(currentPos) + ",";
  json += "\"running\":" + String(remainingSteps > 0 ? "true" : "false") + ",";
  json += "\"jog\":" + String(jogDir) + ",";
  json += "\"osc\":" + String(oscEnabled ? "true" : "false") + ",";
  json += "\"halfStep\":" + String(halfStepMode ? "true" : "false") + ",";
  json += "\"delayMs\":" + String(stepDelayMs) + ",";
  json += "\"led\":" + String(ledState ? "true" : "false") + ",";
  json += "\"pins\":[" + String(motorPins[0]) + "," + String(motorPins[1]) + "," + String(motorPins[2]) + "," + String(motorPins[3]) + "]";
  json += "}";
  return json;
}

void sendStatus() {
  server.send(200, "application/json", buildStatusJson());
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleMode() {
  String m = server.arg("m");
  stopAllMotion();
  setupMotorPinsForMode(m == "dc" ? MODE_DC : MODE_STEPPER);
  sendStatus();
}

void handleStepperMove() {
  if (currentMode != MODE_STEPPER) setupMotorPinsForMode(MODE_STEPPER);
  oscEnabled = false;
  jogDir = 0;
  long steps = server.hasArg("steps") ? server.arg("steps").toInt() : 50;
  int dir = server.hasArg("dir") ? server.arg("dir").toInt() : 1;
  if (server.hasArg("ms")) stepDelayMs = constrain(server.arg("ms").toInt(), 1, 100);
  moveDir = (dir >= 0) ? 1 : -1;
  remainingSteps = constrain(abs(steps), 0, 50000);
  lastStepMicros = 0;
  sendStatus();
}

void handleStepperJog() {
  if (currentMode != MODE_STEPPER) setupMotorPinsForMode(MODE_STEPPER);
  oscEnabled = false;
  remainingSteps = 0;
  int dir = server.hasArg("dir") ? server.arg("dir").toInt() : 0;
  if (server.hasArg("ms")) stepDelayMs = constrain(server.arg("ms").toInt(), 1, 100);
  jogDir = (dir > 0) ? 1 : (dir < 0 ? -1 : 0);
  if (jogDir == 0) releaseCoils();
  lastStepMicros = 0;
  sendStatus();
}

void handleStepperSpeed() {
  if (server.hasArg("ms")) {
    stepDelayMs = constrain(server.arg("ms").toInt(), 1, 100);
  }
  sendStatus();
}

void handleStepperHalf() {
  halfStepMode = server.arg("en").toInt() != 0;
  stepPhase = 0;
  sendStatus();
}

void handleStepperZero() {
  currentPos = 0;
  sendStatus();
}

void handleStepperOsc() {
  if (currentMode != MODE_STEPPER) setupMotorPinsForMode(MODE_STEPPER);
  remainingSteps = 0;
  jogDir = 0;
  bool en = server.arg("en").toInt() != 0;
  if (server.hasArg("steps")) oscStrokeSteps = constrain(server.arg("steps").toInt(), 5, 10000);
  if (server.hasArg("pause")) oscPauseMs = constrain(server.arg("pause").toInt(), 0, 10000);
  if (server.hasArg("ms")) stepDelayMs = constrain(server.arg("ms").toInt(), 1, 100);

  oscEnabled = en;
  oscStepsDone = 0;
  oscDir = 1;
  oscPauseUntilMs = 0;
  if (!oscEnabled) releaseCoils();
  sendStatus();
}

void handleDc() {
  oscEnabled = false;
  remainingSteps = 0;
  jogDir = 0;
  String ch = server.arg("ch");
  int dir = server.arg("dir").toInt();
  int spd = server.hasArg("spd") ? server.arg("spd").toInt() : 75;
  if (ch == "A") {
    dcDirA = dir;
    dcPwmA = spd;
    applyDcChannel(0, dcDirA, dcPwmA);
  } else {
    dcDirB = dir;
    dcPwmB = spd;
    applyDcChannel(1, dcDirB, dcPwmB);
  }
  sendStatus();
}

void handleDcBoth() {
  oscEnabled = false;
  remainingSteps = 0;
  jogDir = 0;
  dcDirA = server.arg("da").toInt();
  dcDirB = server.arg("db").toInt();
  dcPwmA = server.hasArg("sa") ? server.arg("sa").toInt() : 75;
  dcPwmB = server.hasArg("sb") ? server.arg("sb").toInt() : 75;
  applyDcChannel(0, dcDirA, dcPwmA);
  applyDcChannel(1, dcDirB, dcPwmB);
  sendStatus();
}

void handleStop() {
  stopAllMotion();
  sendStatus();
}

void handleRelease() {
  stopAllMotion();
  sendStatus();
}

void handlePins() {
  int p1 = server.hasArg("p1") ? constrain(server.arg("p1").toInt(), 0, 21) : motorPins[0];
  int p2 = server.hasArg("p2") ? constrain(server.arg("p2").toInt(), 0, 21) : motorPins[1];
  int p3 = server.hasArg("p3") ? constrain(server.arg("p3").toInt(), 0, 21) : motorPins[2];
  int p4 = server.hasArg("p4") ? constrain(server.arg("p4").toInt(), 0, 21) : motorPins[3];
  savePins(p1, p2, p3, p4);
  sendStatus();
}

void handleLed() {
  setLed(server.arg("on").toInt() != 0);
  sendStatus();
}

// ====================================================================
// SETUP & LOOP
// ====================================================================
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== C3-Mini Motor Studio Booting ===");

  pinMode(LED_BUILTIN_PIN, OUTPUT);
  setLed(false);

  loadPins();
  setupMotorPinsForMode(MODE_STEPPER);
  Serial.printf("[MOTOR] Pins: IN1=%d, IN2=%d, IN3=%d, IN4=%d\n",
                motorPins[0], motorPins[1], motorPins[2], motorPins[3]);

  // Connect to local Wi-Fi (ESP32-C3 SuperMini needs reduced TX power for stable antenna coupling)
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.setHostname(DEVICE_NAME);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("[WIFI] Connecting to %s", WIFI_SSID);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    setLed(!ledState);
    delay(250);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    setLed(true);
    Serial.printf("\n[WIFI] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    setLed(false);
    Serial.println("\n[WIFI] Station timeout, starting fallback SoftAP...");
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.printf("[WIFI] SoftAP IP: %s\n", WiFi.softAPIP().toString().c_str());
  }

  if (MDNS.begin(DEVICE_NAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[MDNS] http://%s.local ready\n", DEVICE_NAME);
  }

  // Register web endpoints
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/mode", HTTP_GET, handleMode);
  server.on("/api/stepper/move", HTTP_GET, handleStepperMove);
  server.on("/api/stepper/jog", HTTP_GET, handleStepperJog);
  server.on("/api/stepper/speed", HTTP_GET, handleStepperSpeed);
  server.on("/api/stepper/half", HTTP_GET, handleStepperHalf);
  server.on("/api/stepper/zero", HTTP_GET, handleStepperZero);
  server.on("/api/stepper/osc", HTTP_GET, handleStepperOsc);
  server.on("/api/dc", HTTP_GET, handleDc);
  server.on("/api/dc/both", HTTP_GET, handleDcBoth);
  server.on("/api/stop", HTTP_GET, handleStop);
  server.on("/api/release", HTTP_GET, handleRelease);
  server.on("/api/pins", HTTP_GET, handlePins);
  server.on("/api/led", HTTP_GET, handleLed);

  server.begin();
  Serial.println("[HTTP] Server started on port 80.");
}

void loop() {
  server.handleClient();

  if (currentMode != MODE_STEPPER) return;

  unsigned long nowUs = micros();
  unsigned long intervalUs = stepDelayMs * 1000UL;

  if (nowUs - lastStepMicros < intervalUs) return;

  if (jogDir != 0) {
    lastStepMicros = nowUs;
    doSingleStep(jogDir);
  } else if (remainingSteps > 0) {
    lastStepMicros = nowUs;
    doSingleStep(moveDir);
    remainingSteps--;
    if (remainingSteps == 0) {
      // Auto-release coils at end of move to keep micro stepper cool
      releaseCoils();
    }
  } else if (oscEnabled) {
    if (millis() < oscPauseUntilMs) return;
    lastStepMicros = nowUs;
    doSingleStep(oscDir);
    oscStepsDone++;
    if (oscStepsDone >= oscStrokeSteps) {
      oscStepsDone = 0;
      oscDir = -oscDir;
      oscPauseUntilMs = millis() + oscPauseMs;
      releaseCoils();
    }
  }
}
