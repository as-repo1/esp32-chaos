#include <Arduino.h>

static constexpr int WB3L_RX_PIN = 6; // Connect to WB3L TX1 (P11)
static constexpr int WB3L_TX_PIN = 7; // Connect to WB3L RX1 (P10)
static constexpr uint32_t BAUD = 115200;

HardwareSerial TargetSerial(1);

void setup() {
  Serial.setRxBufferSize(16384);
  Serial.setTxBufferSize(8192);
  Serial.begin(BAUD);

  TargetSerial.setRxBufferSize(8192);
  TargetSerial.setTxBufferSize(16384);
  TargetSerial.begin(BAUD, SERIAL_8N1, WB3L_RX_PIN, WB3L_TX_PIN);
}

void loop() {
  uint8_t buf[256];

  int usbAvail = Serial.available();
  if (usbAvail > 0) {
    int space = TargetSerial.availableForWrite();
    if (space > 0) {
      size_t toRead = (size_t)min(usbAvail, min(space, (int)sizeof(buf)));
      size_t n = Serial.read(buf, toRead);
      if (n > 0) TargetSerial.write(buf, n);
    }
  }

  int uartAvail = TargetSerial.available();
  if (uartAvail > 0) {
    size_t toRead = (size_t)min(uartAvail, (int)sizeof(buf));
    size_t n = TargetSerial.read(buf, toRead);
    if (n > 0) Serial.write(buf, n);
  }
}
