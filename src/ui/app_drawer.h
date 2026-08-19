#pragma once
#include "../display/app_base.h"
#include "../../include/config.h"
namespace AppDrawer {
    void init(AppBase** apps, uint8_t count);
    void reset();
    void render();
    // Returns selected app index (>=0) on RIGHT_SINGLE, or -1 otherwise
    int8_t onButton(const ButtonEvent& ev);
}
