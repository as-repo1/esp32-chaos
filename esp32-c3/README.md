# ESP32-C3 SuperMini Projects (`esp32-c3/`)

Firmware, companion tools, BLE remotes, and wiring references for **ESP32-C3 SuperMini / DevKitM-1** boards.

| Project / File | Description |
| :--- | :--- |
| [`c3_light_studio/`](c3_light_studio/README.md) | **Chaos Light** smart LED, 7-page SH1106 OLED & Mochi studio (32 scenes, Monitor/Wall Ambilight, WLED/DDP, `ArduinoOTA`/HTTP OTA) + `tools/` |
| [`c3_lumios/`](c3_lumios/c3_lumios.ino) | **LumiOS C3** modular firmware with NVS dynamic GPIO `PinConfig`, BLE Media Dial, 4 OLED mini-games, sonar/servo radar |
| [`c3_wled_mini/`](c3_wled_mini/c3_wled_mini.ino) | **C3-Mini Motor Studio** WebServer controller for DRV8833 stepper / dual-DC motors & LEDs |
| [`c3_deskhud/`](c3_deskhud/README.md) | **DeskHUD C3** Wi-Fi + USB Serial Linux PC OLED companion + [`deskhud_daemon.py`](c3_deskhud/daemon/deskhud_daemon.py) |
| [`c3_uart_bridge/`](c3_uart_bridge/README.md) | `115200`-baud USB-CDC to UART programmer (`GPIO 6/7`) for flashing BK7231T / WB3L via `ltchiptool` |
| [`ble_remote.html`](ble_remote.html) | Standalone offline Web Bluetooth remote + `Now Playing -> OLED` 64×64 pixel cover-art pusher |
| [`WIRING.md`](WIRING.md) | ESP32-C3 SuperMini pinout & subsystem wiring guide |
| [`flash_wled.py`](flash_wled.py) | `esptool` flasher + Improv Wi-Fi provisioner for [`WLED_16.0.1_ESP32-C3.bin`](WLED_16.0.1_ESP32-C3.bin) |
