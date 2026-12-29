import sys

with open('src/display/display_manager.cpp', 'r') as f:
    content = f.read()

target = '''        if (WiFi.status() == WL_CONNECTED) {
            char ipBuf[28];
            snprintf(ipBuf, sizeof(ipBuf), "IP: %s", WiFi.localIP().toString().c_str());
            _oled.print(ipBuf);
        } else {
            _oled.print("WiFi: Connecting...");
        }'''

replacement = '''        if (WiFi.status() == WL_CONNECTED) {
            char ipBuf[28];
            snprintf(ipBuf, sizeof(ipBuf), "IP: %s", WiFi.localIP().toString().c_str());
            _oled.print(ipBuf);
        } else if (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) {
            _oled.print("AP: NanoDeck-Setup");
        } else {
            _oled.print("WiFi: Connecting...");
        }'''

if target in content:
    with open('src/display/display_manager.cpp', 'w') as f:
        f.write(content.replace(target, replacement))
    print("Patched.")
else:
    print("Target not found.")
