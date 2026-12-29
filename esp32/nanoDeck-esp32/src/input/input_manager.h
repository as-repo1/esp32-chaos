#pragma once
#include "../../include/config.h"

namespace InputManager {
    void begin();
    void update();  // called every ~5ms from input task
}
