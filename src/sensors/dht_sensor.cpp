#include "dht_sensor.h"
#include <DHT.h>
#include "../../include/config.h"

static DHT dht(PIN_DHT, DHT_TYPE);

namespace DhtSensor {
void begin() { dht.begin(); }

bool read(float& temp_c, float& humidity_pct) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (isnan(t) || isnan(h)) return false;
    temp_c       = t;
    humidity_pct = h;
    return true;
}
} // namespace DhtSensor
