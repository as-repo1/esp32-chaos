#pragma once
#include "../../include/config.h"

namespace NetworkManager {
    void begin();
    void loop();
    bool isConnected();
    void fetchAll();
    void postAsync(const char* url);
}
