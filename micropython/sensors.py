# ==============================================================================
# 🌍 AMBIENT CLIMATE & ATMOSPHERIC RADAR SENSOR MANAGER FOR MICROPYTHON
# ==============================================================================
import time
import machine
import dht
import config
from bmp180 import BMP180

class SensorManager:
    def __init__(self):
        # Initialize I2C Bus & BMP180 Sensor
        self.i2c = machine.I2C(
            config.I2C_BUS, 
            sda=machine.Pin(config.I2C_SDA_PIN), 
            scl=machine.Pin(config.I2C_SCL_PIN), 
            freq=config.I2C_FREQ
        )
        self.bmp = BMP180(self.i2c)
        
        # Initialize Digital Climate Sensor (DHT11 on GPIO 4)
        try:
            self.dht_sensor = dht.DHT11(machine.Pin(config.DHT_PIN))
        except Exception:
            self.dht_sensor = None

        self.temp_c = 24.5
        self.humidity = 48.0
        self.pressure_hpa = 1013.25
        self.metric_units = True  # True = Celsius (°C/m), False = Fahrenheit (°F/ft)
        
        # Historical Trend Buffer for Atmos Radar (Max 60 Samples = 1 hour history)
        self.history_limit = 60
        self.pressure_history = []
        self.temp_history = []

        self._last_sample_ms = 0
        self._last_trend_ms = 0
        self.poll_sensors()

    def poll_sensors(self):
        # Sample DHT11 temperature & humidity
        if self.dht_sensor:
            try:
                self.dht_sensor.measure()
                t = self.dht_sensor.temperature()
                h = self.dht_sensor.humidity()
                if 0 <= h <= 100:
                    self.humidity = float(h)
                if -20 <= t <= 70:
                    self.temp_c = float(t)
            except Exception as e:
                pass # Retain previous valid reading on temporary sensor jitter

        # Sample BMP180 atmospheric air pressure & high-resolution temperature
        if self.bmp.hardware_present:
            p = self.bmp.read_pressure_hpa()
            if 700 <= p <= 1200:
                self.pressure_hpa = p
            bmp_t = self.bmp.read_temperature()
            if not self.dht_sensor and -20 <= bmp_t <= 70:
                self.temp_c = float(bmp_t)

    def update(self):
        now = time.ticks_ms()
        if time.ticks_diff(now, self._last_sample_ms) >= config.SENSOR_POLL_MS:
            self._last_sample_ms = now
            self.poll_sensors()
            
            # Record historical sample for trend graph every minute
            if time.ticks_diff(now, self._last_trend_ms) >= config.TREND_POLL_MS or len(self.pressure_history) == 0:
                self._last_trend_ms = now
                self.pressure_history.append(self.pressure_hpa)
                self.temp_history.append(self.temp_c)
                if len(self.pressure_history) > self.history_limit:
                    self.pressure_history.pop(0)
                    self.temp_history.pop(0)
                return True
        return False

    def toggle_units(self):
        self.metric_units = not self.metric_units
        unit_str = "°C / Meters" if self.metric_units else "°F / Feet"
        print(f"[SENSORS] Swapped measurement display units to: {unit_str}")

    def get_temperature(self):
        if self.metric_units:
            return round(self.temp_c, 1)
        else:
            return round(self.temp_c * 1.8 + 32.0, 1)

    def get_temp_unit_symbol(self):
        return "C" if self.metric_units else "F"

    def get_humidity(self):
        return round(self.humidity, 0)

    def get_pressure_hpa(self):
        return round(self.pressure_hpa, 1)

    def get_forecast_string(self):
        if len(self.pressure_history) < 2:
            return "SAMPLING CLATE..."
        diff = self.pressure_history[-1] - self.pressure_history[0]
        if diff > 1.5:
            return "CLEARING & FAIR  "
        elif diff < -1.5:
            return "STORM WARNING!   "
        elif diff > 0.4:
            return "RISING TENSION   "
        elif diff < -0.4:
            return "LOW PRESSURE AIR "
        else:
            return "STABLE NORMAL    "

    def clear_history(self):
        self.pressure_history.clear()
        self.temp_history.clear()
        self.pressure_history.append(self.pressure_hpa)
        self.temp_history.append(self.temp_c)
        print("[SENSORS] Atmospheric trend history memory cleared.")

# Global single instance of SensorManager
sensor_manager = SensorManager()
