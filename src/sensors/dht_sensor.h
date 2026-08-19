#pragma once
namespace DhtSensor {
    void begin();
    bool read(float& temp_c, float& humidity_pct);
}
