#include "bmp_sensor.h"
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include "../../include/config.h"

static Adafruit_BMP280 bmp;
static bool _ok = false;

namespace BmpSensor {
bool begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    _ok = bmp.begin(BMP_ADDRESS);
    if (!_ok) {
        // Try alternate address
        _ok = bmp.begin(0x77);
    }
    if (_ok) {
        bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                        Adafruit_BMP280::SAMPLING_X2,
                        Adafruit_BMP280::SAMPLING_X16,
                        Adafruit_BMP280::FILTER_X4,
                        Adafruit_BMP280::STANDBY_MS_1);
    }
    return _ok;
}

bool read(float& pressure_hPa, float& altitude_m) {
    if (!_ok) { pressure_hPa = 1013.25f; altitude_m = 0; return false; }
    pressure_hPa = bmp.readPressure() / 100.0f;   // Pa -> hPa
    altitude_m   = bmp.readAltitude(1013.25f);
    return true;
}
} // namespace BmpSensor
