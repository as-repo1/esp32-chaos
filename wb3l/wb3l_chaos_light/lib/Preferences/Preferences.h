#pragma once

#include <Arduino.h>

class Preferences {
  public:
    Preferences() = default;
    ~Preferences() = default;

    bool begin(const char *name, bool readOnly = false, const char *partition_label = nullptr);
    void end();

    bool clear();
    bool remove(const char *key);

    size_t putChar(const char *key, int8_t value);
    size_t putUChar(const char *key, uint8_t value);
    size_t putShort(const char *key, int16_t value);
    size_t putUShort(const char *key, uint16_t value);
    size_t putLong(const char *key, int32_t value);
    size_t putBool(const char *key, bool value);
    size_t putString(const char *key, const char *value);
    size_t putString(const char *key, const String &value);
    size_t putBytes(const char *key, const void *value, size_t len);

    int8_t getChar(const char *key, int8_t defaultValue = 0);
    uint8_t getUChar(const char *key, uint8_t defaultValue = 0);
    int16_t getShort(const char *key, int16_t defaultValue = 0);
    uint16_t getUShort(const char *key, uint16_t defaultValue = 0);
    int32_t getLong(const char *key, int32_t defaultValue = 0);
    bool getBool(const char *key, bool defaultValue = false);
    String getString(const char *key, String defaultValue = String());
    size_t getBytesLength(const char *key);
    size_t getBytes(const char *key, void *buf, size_t maxLen);

  private:
    bool _readOnly = true;
    bool _dirty = false;
    bool _loaded = false;

    void loadFromFlash();
    void saveToFlash();
};
