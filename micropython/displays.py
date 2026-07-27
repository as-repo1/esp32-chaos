# ==============================================================================
# 🖥️ DUAL DISPLAY RENDERING ENGINE (OLED + ZERO-FLICKER TFT) FOR MICROPYTHON
# ==============================================================================
import time
import gc
import machine
import config
from ssd1306 import SSD1306_I2C
from st7735 import ST7735
from sensors import sensor_manager
from pomodoro import pomo_engine
from workstation import station_manager, MODE_HOME, MODE_FOCUS, MODE_ATMOS, MODE_SYS, VIEW_PRESSURE
from theme import theme_manager

class WorkstationDisplayManager:
    def __init__(self):
        # 1. Initialize OLED Telemetry Banner Display (I2C)
        try:
            self.oled = SSD1306_I2C(config.OLED_WIDTH, config.OLED_HEIGHT, sensor_manager.i2c, addr=config.OLED_ADDR)
            self.oled_present = True
            print("[DISPLAYS] OLED telemetry strip initialized successfully.")
        except Exception as e:
            print(f"[WARNING] OLED Display init failed: {e}")
            self.oled_present = False

        # 2. Initialize Color TFT Executive Monitor (Hardware SPI)
        try:
            self.spi = machine.SPI(
                config.TFT_SPI_BUS,
                baudrate=config.TFT_SPI_FREQ,
                polarity=0,
                phase=0,
                sck=machine.Pin(config.TFT_SCLK_PIN),
                mosi=machine.Pin(config.TFT_MOSI_PIN)
            )
            self.tft = ST7735(
                self.spi,
                cs_pin=config.TFT_CS_PIN,
                dc_pin=config.TFT_DC_PIN,
                rst_pin=config.TFT_RST_PIN,
                width=config.TFT_WIDTH,
                height=config.TFT_HEIGHT,
                rotation=2
            )
            self.tft_present = True
            print("[DISPLAYS] High-speed ST7735 TFT graphics monitor initialized at 20MHz.")
        except Exception as e:
            print(f"[WARNING] TFT Display init failed: {e}")
            self.tft_present = False

        # Caching variables for zero-flicker partial updates
        self.last_mode = -1
        self.last_dim = False
        self.last_theme = -1
        self.last_pomo_sec = -1
        self.last_pomo_state = ""
        self.last_temp = -999.0
        self.last_hum = -999.0
        self.last_pres = -999.0
        self.last_atmos_view = ""

        if self.tft_present:
            self.draw_splash()

    def draw_splash(self):
        self.tft.fill_screen(0x0000)
        # Geometric Corner Brackets
        self.tft.draw_rect(4, 4, config.TFT_WIDTH - 8, config.TFT_HEIGHT - 8, 0x39E7)
        self.tft.draw_rect(6, 6, config.TFT_WIDTH - 12, config.TFT_HEIGHT - 12, 0xFFFF)
        
        # Signature Nothing Crimson Red Status Dot
        self.tft.fill_circle(config.TFT_WIDTH // 2, 45, 8, 0xE000)
        
        self.tft.draw_string_zero_flicker("NOTHING", (config.TFT_WIDTH - (7*16))//2, 68, 0xFFFF, 0x0000, size=2)
        self.tft.draw_string_zero_flicker("STATION OS v2.1", 14, 98, 0x7BEF, 0x0000, size=1)
        self.tft.draw_string_zero_flicker("MICROPYTHON...", 20, 126, 0x07E0, 0x0000, size=1)

    def render_oled(self, ip_str, keypress_count):
        if not self.oled_present:
            return
        
        self.oled.fill(0)
        # Top Header Brand
        self.oled.text("NOTHING STATION", 4, 0, 1)
        self.oled.hline(0, 10, config.OLED_WIDTH, 1)
        
        # Telemetry Ticker
        self.oled.text(f"MOD:{station_manager.get_mode_title()[:11]}", 0, 15, 1)
        self.oled.text(f"RAM:{gc.mem_free() // 1024}KB KEYS:{keypress_count}", 0, 27, 1)
        self.oled.text(f"UP :{station_manager.get_uptime_formatted()}", 0, 39, 1)
        
        # Active Web Companion Dashboard IP Address
        self.oled.text(f"IP:{ip_str}", 0, 52, 1)
        self.oled.show()

    def render_tft(self, ip_str, keypress_count):
        if not self.tft_present:
            return

        mode = station_manager.current_mode
        dim = station_manager.dim_focus_mode
        cur_theme = theme_manager.get_theme()
        pal = theme_manager.get_palette()
        pomo_state = pomo_engine.state
        atmos_view = station_manager.atmos_view

        # Check if full layout refresh is required (Mode switch or theme rotation)
        full_layout = (
            mode != self.last_mode or 
            dim != self.last_dim or 
            cur_theme != self.last_theme or 
            (mode == MODE_FOCUS and pomo_state != self.last_pomo_state) or
            (mode == MODE_ATMOS and atmos_view != self.last_atmos_view) or
            station_manager.consume_redraw_flag()
        )

        if full_layout:
            self.tft.fill_screen(pal.bg)
            self.last_mode = mode
            self.last_dim = dim
            self.last_theme = cur_theme
            self.last_pomo_state = pomo_state
            self.last_atmos_view = atmos_view

            # Reset numerical value caches to guarantee zero-flicker re-render over new theme background
            self.last_pomo_sec = -1
            self.last_temp = -999.0
            self.last_hum = -999.0
            self.last_pres = -999.0

            border_color = pal.bg if dim else pal.border
            self.tft.draw_rect(2, 2, config.TFT_WIDTH - 4, config.TFT_HEIGHT - 4, border_color)
            
            # Title bar header
            self.tft.fill_rect(4, 4, config.TFT_WIDTH - 8, 18, pal.bg if dim else pal.fg)
            title_fg = pal.fg if dim else pal.bg
            title_bg = pal.bg if dim else pal.fg
            self.tft.draw_string_zero_flicker(station_manager.get_mode_title()[:14], 8, 9, title_fg, title_bg, size=1)
            
            # Status dot indicator
            self.tft.fill_circle(config.TFT_WIDTH - 14, 13, 3, pal.accent)

            # Footer navigation tip
            tip = ""
            if mode == MODE_HOME:      tip = "[R]:SWAP MET/IMP "
            elif mode == MODE_FOCUS:   tip = "[R]:PAUSE H:RST  "
            elif mode == MODE_ATMOS:   tip = "[R]:SWAP PRES/TMP"
            elif mode == MODE_SYS:     tip = "[R]:CYCLE THEMES "
            self.tft.draw_string_zero_flicker(tip, 6, config.TFT_HEIGHT - 14, pal.secondary, pal.bg, size=1)

        # Dispatch Mode Content Rendering
        if mode == MODE_HOME:
            self._render_home(pal, full_layout)
        elif mode == MODE_FOCUS:
            self._render_focus(pal, full_layout)
        elif mode == MODE_ATMOS:
            self._render_atmos(pal, full_layout)
        elif mode == MODE_SYS:
            self._render_sys(pal, ip_str, keypress_count, full_layout)

    def _render_home(self, pal, full_layout):
        t = sensor_manager.get_temperature()
        h = sensor_manager.get_humidity()
        p = sensor_manager.get_pressure_hpa()

        if full_layout:
            self.tft.draw_string_zero_flicker("AMBIENT CLIMATE", 10, 30, pal.fg, pal.bg, size=1)
            for x in range(8, config.TFT_WIDTH - 8, 4):
                self.tft.draw_pixel(x, 42, pal.secondary)
                self.tft.draw_pixel(x, 86, pal.secondary)
            self.tft.draw_string_zero_flicker("AIR PRESSURE:", 10, 94, pal.fg, pal.bg, size=1)

        if full_layout or t != self.last_temp:
            self.last_temp = t
            t_str = f"{t:-4.1f} {sensor_manager.get_temp_unit_symbol()}  "
            self.tft.draw_string_zero_flicker(t_str, 10, 50, pal.fg, pal.bg, size=2)

        if full_layout or h != self.last_hum:
            self.last_hum = h
            h_str = f"HUMIDITY: {h:3.0f}% RH "
            self.tft.draw_string_zero_flicker(h_str, 10, 74, pal.secondary, pal.bg, size=1)

        if full_layout or p != self.last_pres:
            self.last_pres = p
            p_str = f"{p:-4.0f} hPa  "
            self.tft.draw_string_zero_flicker(p_str, 10, 108, pal.highlight, pal.bg, size=2)
            self.tft.draw_string_zero_flicker(sensor_manager.get_forecast_string(), 10, 128, pal.accent, pal.bg, size=1)

    def _render_focus(self, pal, full_layout):
        if full_layout:
            label = pomo_engine.state
            lx = max((config.TFT_WIDTH - (len(label)*6)) // 2, 0)
            self.tft.fill_rect(8, 30, config.TFT_WIDTH - 16, 12, pal.bg)
            self.tft.draw_string_zero_flicker(label, lx, 32, pal.fg, pal.bg, size=1)
            
            bar_w = config.TFT_WIDTH - 28
            self.tft.draw_rect(14, 90, bar_w, 12, pal.secondary)

        cur_sec = pomo_engine.remaining_seconds
        if full_layout or cur_sec != self.last_pomo_sec:
            self.last_pomo_sec = cur_sec
            time_str = pomo_engine.get_formatted_time()
            tx = max((config.TFT_WIDTH - (len(time_str)*24)) // 2, 4)
            text_color = pal.fg if pomo_engine.is_running() else pal.secondary
            self.tft.draw_string_zero_flicker(time_str, tx, 52, text_color, pal.bg, size=3)

            # Progress bar update
            bar_w = config.TFT_WIDTH - 28
            max_fill = bar_w - 4
            fill_px = int(pomo_engine.get_progress_ratio() * max_fill)
            fill_px = min(max(fill_px, 0), max_fill)
            
            if fill_px > 0:
                self.tft.fill_rect(16, 92, fill_px, 8, pal.accent)
            if fill_px < max_fill:
                self.tft.fill_rect(16 + fill_px, 92, max_fill - fill_px, 8, pal.bg)

            s_str = f"SESSIONS DONE: {pomo_engine.completed_sessions:2d}"
            self.tft.draw_string_zero_flicker(s_str, 10, 114, pal.secondary, pal.bg, size=1)

        if pomo_engine.alert_active:
            self.tft.fill_rect(10, 130, config.TFT_WIDTH - 20, 14, pal.accent)
            self.tft.draw_string_zero_flicker("TIME EXPIRED!", 18, 133, pal.bg, pal.accent, size=1)
        elif full_layout:
            self.tft.fill_rect(10, 130, config.TFT_WIDTH - 20, 14, pal.bg)

    def _render_atmos(self, pal, full_layout):
        if not full_layout:
            return
        
        title = "PRESSURE TREND (hPa)" if station_manager.atmos_view == VIEW_PRESSURE else "TEMP HISTORY (°Deg)"
        self.tft.draw_string_zero_flicker(title[:18], 8, 28, pal.fg, pal.bg, size=1)

        graph_x, graph_y, graph_w, graph_h = 14, 44, config.TFT_WIDTH - 28, 70
        self.tft.draw_rect(graph_x, graph_y, graph_w, graph_h, pal.secondary)
        self.tft.fill_rect(graph_x + 1, graph_y + 1, graph_w - 2, graph_h - 2, pal.bg)

        history = sensor_manager.pressure_history if station_manager.atmos_view == VIEW_PRESSURE else sensor_manager.temp_history
        count = len(history)
        if count < 2:
            self.tft.draw_string_zero_flicker("SAMPLING CLATE...", 18, 74, pal.secondary, pal.bg, size=1)
            return

        min_val = min(history)
        max_val = max(history)
        if max_val - min_val < 2.0:
            max_val = min_val + 2.0

        step_x = max((graph_w - 4) // count, 1)
        for i in range(count - 1):
            val1, val2 = history[i], history[i+1]
            y1 = graph_y + graph_h - 4 - int(((val1 - min_val) / (max_val - min_val)) * (graph_h - 8))
            y2 = graph_y + graph_h - 4 - int(((val2 - min_val) / (max_val - min_val)) * (graph_h - 8))
            x1 = graph_x + 2 + (i * step_x)
            x2 = graph_x + 2 + ((i + 1) * step_x)
            self.tft.draw_line(x1, y1, x2, y2, pal.accent)
            self.tft.fill_circle(x2, y2, 1, pal.fg)

        stat_str = f"MIN:{min_val:4.0f} MAX:{max_val:4.0f}"
        self.tft.draw_string_zero_flicker(stat_str, 12, 120, pal.secondary, pal.bg, size=1)

    def _render_sys(self, pal, ip_str, keypress_count, full_layout):
        if full_layout:
            self.tft.draw_string_zero_flicker("SYSTEM & THEMES", 10, 28, pal.fg, pal.bg, size=1)
            for x in range(8, config.TFT_WIDTH - 8, 4):
                self.tft.draw_pixel(x, 38, pal.secondary)
            self.tft.draw_string_zero_flicker("CPU FQ: 240 MHz Dual", 10, 44, pal.secondary, pal.bg, size=1)
            self.tft.draw_string_zero_flicker(f"IP: {ip_str}"[:18], 8, 126, pal.accent, pal.bg, size=1)

        ram_kb = gc.mem_free() // 1024
        self.tft.draw_string_zero_flicker(f"RAM   : {ram_kb:3d} KB Free  ", 10, 60, pal.secondary, pal.bg, size=1)
        self.tft.draw_string_zero_flicker(f"KEYS  : {keypress_count:5d} Taps   ", 10, 76, pal.secondary, pal.bg, size=1)
        self.tft.draw_string_zero_flicker(f"UPTIME: {station_manager.get_uptime_formatted()} ", 10, 92, pal.secondary, pal.bg, size=1)
        self.tft.draw_string_zero_flicker(f"THEME : {pal.name:<10}", 10, 110, pal.highlight, pal.bg, size=1)

# Global single instance of WorkstationDisplayManager
display_manager = WorkstationDisplayManager()
