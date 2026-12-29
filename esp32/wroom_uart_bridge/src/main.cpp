#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>

#if __has_include("credentials.h")
#include "credentials.h"
#else
static constexpr const char* WIFI_SSID = "YOUR_WIFI_SSID";
static constexpr const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
#endif

// Pins chosen to match D-labeled top-row pins on DOIT ESP32-WROOM-32 DevKit
static constexpr int CBU_RX_PIN = 26; // ESP32 D26 (RX) <- CBU TXD1 (P11)
static constexpr int CBU_TX_PIN = 27; // ESP32 D27 (TX) -> CBU RXD1 (P10)
static constexpr int LED_PIN    = 2;  // Onboard blue LED (on ESP32 D2)
static constexpr uint32_t BAUD  = 115200;

HardwareSerial TargetSerial(2);
WebServer server(80);
unsigned long lastSerialMs = 0;

static void handleRoot() {
  String html = "<!doctype html><html><body style='font-family:sans-serif;background:#111;color:#eee;padding:24px'>"
                "<h2>WROOM UART Bridge (Ready for CBU)</h2>"
                "<p><b>D26</b> &larr; CBU TXD1 &nbsp;|&nbsp; <b>D27</b> &rarr; CBU RXD1 &nbsp;|&nbsp; <b>3V3</b> &rarr; 33 &nbsp;|&nbsp; <b>GND</b> &rarr; G</p>"
                "<p>Baud: 115200 (use <code>ltchiptool flash write -B 115200 -b 115200</code>)</p>"
                "<form method='POST' action='/update' enctype='multipart/form-data'>"
                "<input type='file' name='update' accept='.bin'><button type='submit'>Restore / Update Firmware</button>"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.setRxBufferSize(16384);
  Serial.setTxBufferSize(8192);
  Serial.begin(BAUD);

  TargetSerial.setRxBufferSize(8192);
  TargetSerial.setTxBufferSize(16384);
  TargetSerial.begin(BAUD, SERIAL_8N1, CBU_RX_PIN, CBU_TX_PIN);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("wroom-bridge");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  server.on("/", HTTP_GET, handleRoot);
  server.on(
      "/update", HTTP_POST,
      []() {
        bool ok = !Update.hasError();
        server.send(ok ? 200 : 500, "text/plain", ok ? "OK Rebooting" : "FAIL");
        if (ok) {
          delay(400);
          ESP.restart();
        }
      },
      []() {
        HTTPUpload &up = server.upload();
        if (up.status == UPLOAD_FILE_START) {
          Update.begin(UPDATE_SIZE_UNKNOWN);
        } else if (up.status == UPLOAD_FILE_WRITE) {
          Update.write(up.buf, up.currentSize);
        } else if (up.status == UPLOAD_FILE_END) {
          Update.end(true);
        }
      });
  server.begin();
}

void loop() {
  uint8_t buf[256];
  bool active = false;

  int usbAvail = Serial.available();
  if (usbAvail > 0) {
    int space = TargetSerial.availableForWrite();
    if (space > 0) {
      size_t toRead = (size_t)min(usbAvail, min(space, (int)sizeof(buf)));
      size_t n = Serial.read(buf, toRead);
      if (n > 0) {
        TargetSerial.write(buf, n);
        active = true;
      }
    }
  }

  int uartAvail = TargetSerial.available();
  if (uartAvail > 0) {
    size_t toRead = (size_t)min(uartAvail, (int)sizeof(buf));
    size_t n = TargetSerial.read(buf, toRead);
    if (n > 0) {
      Serial.write(buf, n);
      active = true;
    }
  }

  unsigned long now = millis();
  if (active) {
    lastSerialMs = now;
    digitalWrite(LED_PIN, HIGH);
    return;
  }

  // Keep Wi-Fi OTA responsive only when UART is idle for >1.5s
  if (now - lastSerialMs > 1500) {
    server.handleClient();
    digitalWrite(LED_PIN, (WiFi.status() == WL_CONNECTED && ((now % 1500) < 120)) ? HIGH : LOW);
  }
}
