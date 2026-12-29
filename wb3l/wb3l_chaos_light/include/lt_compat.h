#pragma once

#ifndef ESP_ARDUINO_VERSION
#define ESP_ARDUINO_VERSION 0x020000
#endif
#ifndef ESP_ARDUINO_VERSION_VAL
#define ESP_ARDUINO_VERSION_VAL(major, minor, patch) (((major) << 16) | ((minor) << 8) | (patch))
#endif
