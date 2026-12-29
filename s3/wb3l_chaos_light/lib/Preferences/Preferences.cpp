#include "Preferences.h"

extern "C" {
#include <libretiny.h>
}

// Store settings in a single 4KB flash sector inside LibreTiny's userdata partition
#ifndef FLASH_USERDATA_OFFSET
#define FLASH_USERDATA_OFFSET 0x1E3000
#endif

static constexpr uint32_t PREFS_SECTOR_OFFSET = FLASH_USERDATA_OFFSET;
static constexpr size_t   PREFS_SECTOR_SIZE   = 4096;
static constexpr uint32_t PREFS_MAGIC         = 0x434C5732; // "CLW2"
static constexpr size_t   PREFS_MAX_KEY       = 16;
static constexpr size_t   PREFS_MAX_ENTRIES   = 96;

struct PrefEntry {
    char key[PREFS_MAX_KEY];
    uint16_t len;
    uint16_t offset;
};

struct PrefStore {
    uint32_t magic;
    uint32_t crc;
    uint16_t count;
    uint16_t dataLen;
    PrefEntry entries[PREFS_MAX_ENTRIES];
    uint8_t data[1024];
};
static_assert(sizeof(PrefStore) <= PREFS_SECTOR_SIZE, "PrefStore exceeds 4KB flash sector");

static PrefStore g_store;
static bool g_storeInit = false;

static uint32_t calcCrc32(const uint8_t *buf, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return ~crc;
}

static uint32_t storePayloadCrc(const PrefStore &st) {
    const uint8_t *start = (const uint8_t *)&st.count;
    size_t len = sizeof(PrefStore) - offsetof(PrefStore, count);
    return calcCrc32(start, len);
}

void Preferences::loadFromFlash() {
    if (g_storeInit) return;
    memset(&g_store, 0, sizeof(g_store));
    if (lt_flash_read(PREFS_SECTOR_OFFSET, (uint8_t *)&g_store, sizeof(g_store)) == sizeof(g_store)) {
        if (g_store.magic == PREFS_MAGIC &&
            g_store.count <= PREFS_MAX_ENTRIES &&
            g_store.dataLen <= sizeof(g_store.data) &&
            g_store.crc == storePayloadCrc(g_store)) {
            g_storeInit = true;
            _loaded = true;
            return;
        }
    }
    memset(&g_store, 0, sizeof(g_store));
    g_store.magic = PREFS_MAGIC;
    g_storeInit = true;
    _loaded = true;
}

void Preferences::saveToFlash() {
    if (!g_storeInit) return;
    g_store.magic = PREFS_MAGIC;
    g_store.crc = storePayloadCrc(g_store);
    if (lt_flash_erase_block(PREFS_SECTOR_OFFSET)) {
        lt_flash_write(PREFS_SECTOR_OFFSET, (const uint8_t *)&g_store, sizeof(g_store));
    }
}

static int findEntry(const char *key) {
    if (!key) return -1;
    for (uint16_t i = 0; i < g_store.count; i++) {
        if (strncmp(g_store.entries[i].key, key, PREFS_MAX_KEY) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static void compactAndRemove(int idx) {
    if (idx < 0 || idx >= (int)g_store.count) return;
    uint16_t rmOff = g_store.entries[idx].offset;
    uint16_t rmLen = g_store.entries[idx].len;
    if (rmOff + rmLen < g_store.dataLen) {
        memmove(g_store.data + rmOff, g_store.data + rmOff + rmLen, g_store.dataLen - (rmOff + rmLen));
    }
    g_store.dataLen -= rmLen;
    for (uint16_t i = 0; i < g_store.count; i++) {
        if (g_store.entries[i].offset > rmOff) {
            g_store.entries[i].offset -= rmLen;
        }
    }
    for (uint16_t i = (uint16_t)idx; i + 1 < g_store.count; i++) {
        g_store.entries[i] = g_store.entries[i + 1];
    }
    g_store.count--;
}

bool Preferences::begin(const char *name, bool readOnly, const char *partition_label) {
    (void)name;
    (void)partition_label;
    loadFromFlash();
    _readOnly = readOnly;
    _dirty = false;
    return true;
}

void Preferences::end() {
    if (!_readOnly && _dirty) {
        saveToFlash();
        _dirty = false;
    }
}

bool Preferences::clear() {
    if (_readOnly) return false;
    g_store.count = 0;
    g_store.dataLen = 0;
    _dirty = true;
    return true;
}

bool Preferences::remove(const char *key) {
    if (_readOnly) return false;
    int idx = findEntry(key);
    if (idx < 0) return false;
    compactAndRemove(idx);
    _dirty = true;
    return true;
}

size_t Preferences::putBytes(const char *key, const void *value, size_t len) {
    if (_readOnly || !key || (!value && len > 0)) return 0;
    int idx = findEntry(key);
    if (idx >= 0) {
        if (g_store.entries[idx].len == len &&
            (len == 0 || memcmp(g_store.data + g_store.entries[idx].offset, value, len) == 0)) {
            return len;
        }
        compactAndRemove(idx);
    }
    if (g_store.count >= PREFS_MAX_ENTRIES) return 0;
    if ((size_t)g_store.dataLen + len > sizeof(g_store.data)) return 0;

    PrefEntry &e = g_store.entries[g_store.count++];
    memset(e.key, 0, PREFS_MAX_KEY);
    strncpy(e.key, key, PREFS_MAX_KEY - 1);
    e.offset = g_store.dataLen;
    e.len = (uint16_t)len;
    if (len > 0) memcpy(g_store.data + g_store.dataLen, value, len);
    g_store.dataLen += (uint16_t)len;
    _dirty = true;
    return len;
}

size_t Preferences::getBytesLength(const char *key) {
    int idx = findEntry(key);
    return (idx >= 0) ? g_store.entries[idx].len : 0;
}

size_t Preferences::getBytes(const char *key, void *buf, size_t maxLen) {
    int idx = findEntry(key);
    if (idx < 0 || !buf) return 0;
    size_t n = min((size_t)g_store.entries[idx].len, maxLen);
    if (n > 0) memcpy(buf, g_store.data + g_store.entries[idx].offset, n);
    return n;
}

size_t Preferences::putChar(const char *key, int8_t value) { return putBytes(key, &value, sizeof(value)); }
size_t Preferences::putUChar(const char *key, uint8_t value) { return putBytes(key, &value, sizeof(value)); }
size_t Preferences::putShort(const char *key, int16_t value) { return putBytes(key, &value, sizeof(value)); }
size_t Preferences::putUShort(const char *key, uint16_t value) { return putBytes(key, &value, sizeof(value)); }
size_t Preferences::putLong(const char *key, int32_t value) { return putBytes(key, &value, sizeof(value)); }
size_t Preferences::putBool(const char *key, bool value) { uint8_t v = value ? 1 : 0; return putBytes(key, &v, 1); }
size_t Preferences::putString(const char *key, const char *value) { return putBytes(key, value ? value : "", value ? strlen(value) : 0); }
size_t Preferences::putString(const char *key, const String &value) { return putBytes(key, value.c_str(), value.length()); }

int8_t Preferences::getChar(const char *key, int8_t defaultValue) {
    int8_t v = defaultValue;
    if (getBytesLength(key) == sizeof(v)) getBytes(key, &v, sizeof(v));
    return v;
}
uint8_t Preferences::getUChar(const char *key, uint8_t defaultValue) {
    uint8_t v = defaultValue;
    if (getBytesLength(key) == sizeof(v)) getBytes(key, &v, sizeof(v));
    return v;
}
int16_t Preferences::getShort(const char *key, int16_t defaultValue) {
    int16_t v = defaultValue;
    if (getBytesLength(key) == sizeof(v)) getBytes(key, &v, sizeof(v));
    return v;
}
uint16_t Preferences::getUShort(const char *key, uint16_t defaultValue) {
    uint16_t v = defaultValue;
    if (getBytesLength(key) == sizeof(v)) getBytes(key, &v, sizeof(v));
    return v;
}
int32_t Preferences::getLong(const char *key, int32_t defaultValue) {
    int32_t v = defaultValue;
    if (getBytesLength(key) == sizeof(v)) getBytes(key, &v, sizeof(v));
    return v;
}
bool Preferences::getBool(const char *key, bool defaultValue) {
    uint8_t v = defaultValue ? 1 : 0;
    if (getBytesLength(key) == 1) getBytes(key, &v, 1);
    return v != 0;
}
String Preferences::getString(const char *key, String defaultValue) {
    size_t len = getBytesLength(key);
    int idx = findEntry(key);
    if (idx < 0) return defaultValue;
    String s;
    s.reserve(len + 1);
    for (size_t i = 0; i < len; i++) s += (char)g_store.data[g_store.entries[idx].offset + i];
    return s;
}
