#pragma once
#include "../../include/config.h"

namespace MechSwitch {
    void begin();
    void update();  // call every ~5 ms from dedicated task
}
