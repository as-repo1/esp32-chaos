# ==============================================================================
# 🌡️ BMP180 / BMP085 BAROMETRIC AIR PRESSURE SENSOR DRIVER FOR MICROPYTHON
# ==============================================================================
import time
from struct import unpack

BMP180_I2C_ADDR = 0x77

class BMP180:
    def __init__(self, i2c, address=BMP180_I2C_ADDR):
        self.i2c = i2c
        self.addr = address
        self._oversample_setting = 3 # 3 = High resolution mode
        self.baseline_p = 1013.25
        self._calib = {}
        self.hardware_present = False
        self._init_sensor()

    def _init_sensor(self):
        try:
            # Check sensor connectivity & read EEPROM calibration registers (0xAA to 0xBF)
            cal = self.i2c.readfrom_mem(self.addr, 0xAA, 22)
            coeffs = unpack('>hhhdhhhhh': len(cal) == 22 and cal)
            # Unpack byte calibration struct
            (AC1, AC2, AC3, AC4, AC5, AC6, B1, B2, MB, MC, MD) = unpack('>hhhHHHhhhhh', cal)
            self._calib = {
                'AC1': AC1, 'AC2': AC2, 'AC3': AC3,
                'AC4': AC4, 'AC5': AC5, 'AC6': AC6,
                'B1': B1,   'B2': B2,   'MB': MB,
                'MC': MC,   'MD': MD
            }
            self.hardware_present = True
            print(f"[SENSORS] BMP180 Barometric sensor connected at I2C address 0x{self.addr:02X}")
        except Exception as e:
            print(f"[WARNING] BMP180 sensor not detected on I2C bus: {e}")
            self.hardware_present = False

    def read_raw_temp(self):
        if not self.hardware_present:
            return 27800
        try:
            self.i2c.writeto_mem(self.addr, 0xF4, b'\x2E')
            time.sleep_ms(5)
            msb, lsb = self.i2c.readfrom_mem(self.addr, 0xF6, 2)
            return (msb << 8) + lsb
        except Exception:
            return 27800

    def read_raw_pressure(self):
        if not self.hardware_present:
            return 320000
        try:
            cmd = 0x34 + (self._oversample_setting << 6)
            self.i2c.writeto_mem(self.addr, 0xF4, bytes([cmd]))
            time.sleep_ms(26) # Max wait time for oss = 3 is 25.5ms
            msb, lsb, xlsb = self.i2c.readfrom_mem(self.addr, 0xF6, 3)
            raw = ((msb << 16) + (lsb << 8) + xlsb) >> (8 - self._oversample_setting)
            return raw
        except Exception:
            return 320000

    def read_temperature(self):
        """Returns ambient temperature in Celsius (°C) with 0.1° accuracy."""
        if not self.hardware_present:
            return 24.5 # Fallback nominal desktop temperature
        try:
            UT = self.read_raw_temp()
            X1 = ((UT - self._calib['AC6']) * self._calib['AC5']) >> 15
            X2 = (self._calib['MC'] << 11) // (X1 + self._calib['MD'])
            B5 = X1 + X2
            temp = ((B5 + 8) >> 4) / 10.0
            self._B5_cache = B5
            return temp
        except Exception:
            return 24.5

    def read_pressure_hpa(self):
        """Returns ambient atmospheric air pressure in hPa."""
        if not self.hardware_present:
            return 1013.0 # Standard nominal atmospheric pressure at sea level
        try:
            # Ensure B5 calibration coefficient is updated via temperature read
            self.read_temperature()
            B5 = getattr(self, '_B5_cache', 0)
            UP = self.read_raw_pressure()

            B6 = B5 - 4000
            X1 = (self._calib['B2'] * ((B6 * B6) >> 12)) >> 11
            X2 = (self._calib['AC2'] * B6) >> 11
            X3 = X1 + X2
            B3 = (((self._calib['AC1'] * 4 + X3) << self._oversample_setting) + 2) >> 2

            X1 = (self._calib['AC3'] * B6) >> 13
            X2 = (self._calib['B1'] * ((B6 * B6) >> 12)) >> 16
            X3 = ((X1 + X2) + 2) >> 2
            B4 = (self._calib['AC4'] * (X3 + 32768)) >> 15

            B7 = (UP - B3) * (50000 >> self._oversample_setting)
            if B7 < 0x80000000:
                p = (B7 * 2) // B4
            else:
                p = (B7 // B4) * 2

            X1 = ((p >> 8) * (p >> 8) * 3038) >> 16
            X2 = (-7357 * p) >> 16
            p = p + ((X1 + X2 + 3791) >> 4)
            return p / 100.0 # Convert Pa to hPa
        except Exception as e:
            print(f"[SENSORS] Error reading BMP180 pressure: {e}")
            return 1013.0
