#pragma once
namespace BmpSensor {
    bool begin();
    bool read(float& pressure_hPa, float& altitude_m);
}
