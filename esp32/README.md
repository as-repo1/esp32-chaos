# ESP32 DevKit / WROOM Projects (`esp32/`)

Dual-display desk hubs, retro arcade stations, custom WLED firmware, and UART flasher utilities for **ESP32 (`esp32dev` / WROOM-32)** boards.

| Project | Description |
| :--- | :--- |
| [`nanoDeck-esp32/`](nanoDeck-esp32/README.md) | **NanoDeck** FreeRTOS dual-display mini-OS (ST7735 + SSD1306, Zambretti weather, Docker/system monitor, BLE Cassette, Desk Pet, Nano Jumper) |
| [`chaos-desky/`](chaos-desky/README.md) | **chaos-desky** 13-page TFT / 6-mode OLED desktop hub with 15 watchfaces, 11 themes, Pomodoro, and LittleFS portal |
| [`chaos-STATION/`](chaos-STATION/README.md) | **chaos STATION** dual-display smart weather hub with QR captive portal onboarding and 4 synced themes |
| [`chaos-nothing/`](chaos-nothing/README.md) | **chaos-arcade** dual-screen retro console running Tetris & Dino Run with sensor-seeded RNG |
| [`wled-chaos/`](wled-chaos/platformio_override.ini) | WLED `v16.0.1` fork (`env:chaos_wled_esp32`) with `audioreactive` + custom [`chaos_oled_studio`](wled-chaos/usermods/chaos_oled_studio/usermod_chaos_oled_studio.h) usermod |
| [`esp-web/`](esp-web/src/main.cpp) | Dual-display ST7735 + SSD1306 + SD card + BLE GATT + LittleFS + ArduinoOTA station |
| [`wroom_uart_bridge/`](wroom_uart_bridge/src/main.cpp) | `D26`/`D27` `115200`-baud UART programmer for CBU / BK7231 modules with built-in `/update` web OTA |
