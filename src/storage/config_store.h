#pragma once
#include "../../include/config.h"
namespace ConfigStore {
    void load(AppConfig& cfg);
    void save(const AppConfig& cfg);
}
