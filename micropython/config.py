# ==============================================================================
# ⚙️ NOTHING OS WORKSTATION - MICROPYTHON CONFIGURATION MODULE
# ==============================================================================

# 🌐 Wi-Fi Network credentials & Fallback Access Point Settings
DEFAULT_WIFI_SSID = "Airtel_a204"
DEFAULT_WIFI_PASS = "rahulkhanki"
AP_SSID           = "ChaosNothing-AP"
AP_PASS           = "12345678"
WIFI_CONNECT_TIMEOUT_SEC = 12

# 🔌 I2C Hardware Bus Pins (OLED Banner & BMP180 Pressure Sensor)
I2C_BUS      = 0
I2C_SDA_PIN  = 21
I2C_SCL_PIN  = 22
I2C_FREQ     = 400000  # 400 kHz Fast I2C Bus

# OLED SSD1306 Display Specifications
OLED_ADDR    = 0x3C
OLED_WIDTH   = 128
OLED_HEIGHT  = 64

# Digital Climate Sensor Pin (DHT11)
DHT_PIN      = 4

# SPI Hardware Bus Pins (ST7735 128x160 Color TFT Display)
TFT_SPI_BUS  = 1
TFT_SPI_FREQ = 20000000  # 20 MHz SPI Clock for instantaneous Zero-Flicker graphics
TFT_MOSI_PIN = 13
TFT_SCLK_PIN = 14
TFT_CS_PIN   = 15
TFT_DC_PIN   = 16
TFT_RST_PIN  = 17
TFT_WIDTH    = 128
TFT_HEIGHT   = 160

# Mechanical Switch Inputs (Active LOW with Internal Pullups)
SWITCH_LEFT_PIN  = 25    # Mode Selector / Jump to Home
SWITCH_RIGHT_PIN = 26    # Interactive Actions / Cycle Themes

# ⏱️ System Orchestration Timings (Milliseconds)
UI_TFT_TICK_MS   = 50    # 20 FPS Primary Workstation Card Refresh
UI_OLED_TICK_MS  = 250   # 4 FPS Telemetry Ticker & Clock Refresh
SENSOR_POLL_MS   = 2000  # 2.0 Second DHT/BMP Ambient Climate Sampling Interval
TREND_POLL_MS    = 60000 # 1.0 Minute Weather Trend Historical Record Rate
DEBOUNCE_MS      = 25    # Hardware Switch Contact Debounce Threshold
HOLD_MS          = 600   # Long-Hold Touch Threshold for Secondary Commands
