#pragma once
#include "../../include/config.h"

namespace StorageManager {
    bool begin();
    bool loadConfig(AppConfig& cfg);
    bool saveConfig(const AppConfig& cfg);
}
