#pragma once
#include "config.h"

// ====================================================================
// WI-FI & NETWORK MANAGEMENT (NON-BLOCKING DUAL AP + STA)
// ====================================================================

inline void setupNetwork() {
  WiFi.persistent(false);
  WiFi.disconnect(true);
  delay(50);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  // 1. SoftAP fallback: Fixed Channel 1 with explicit IP config
  IPAddress apIP(192, 168, 4, 1);
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP("LumiOS-Light", "12345678", 1, 0, 4);

  Serial.println("\n========================================================");
  Serial.println(">>> SoftAP Online! SSID: LumiOS-Light (Key: 12345678) <<<");
  Serial.print(">>> Web Server Direct AP URL: http://");
  Serial.print(WiFi.softAPIP());
  Serial.println("/ <<<");
  Serial.println("========================================================");

  // 2. Connect in background to local network (Non-blocking)
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
      Serial.println("\n********************************************************");
      Serial.printf(">>> Connected to Wi-Fi! Assigned IP: %s <<<\n", WiFi.localIP().toString().c_str());
      Serial.print(">>> Web UI: http://");
      Serial.print(WiFi.localIP());
      Serial.println("/ <<<");
      Serial.println("********************************************************\n");
    }
  });

  Serial.printf("[WiFi] Probing initial network '%s' in background...\n", wifi_ssids[0]);
  WiFi.begin(wifi_ssids[0], wifi_passwords[0]);
  staConnecting = true;
  staProbeStart = millis();
  lastStaProbe = millis();

  // Start mDNS responder immediately (resolves on SoftAP and local network)
  if (MDNS.begin("esp32-light")) {
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
    Serial.println(">>> mDNS URL: http://esp32-light.local/ <<<");
  }

  // Synchronize Real-World Clock Time via NTP (IST UTC+5:30 = 19800 sec)
  configTime(19800, 0, "pool.ntp.org", "time.google.com");
}

inline void handleNetworkLoop() {
  if (WiFi.status() == WL_CONNECTED) {
    staConnecting = false;
  } else {
    unsigned long now = millis();
    if (staConnecting && (now - staProbeStart > 15000)) {
      WiFi.disconnect(false); // Stop scanning, lock radio back onto SoftAP Channel 1
      staConnecting = false;
      Serial.println("[WiFi] Scan timed out. Radio locked to SoftAP (Channel 1).");
    }
    if (!staConnecting && (now - lastStaProbe > 8000)) {
      lastStaProbe = now;
      currentWifiNet = (currentWifiNet + 1) % numWifiNets;
      Serial.printf("[WiFi] Probing '%s' in background...\n", wifi_ssids[currentWifiNet]);
      WiFi.begin(wifi_ssids[currentWifiNet], wifi_passwords[currentWifiNet]);
      staConnecting = true;
      staProbeStart = now;
    }
  }
}
