# ==============================================================================
# 🗄️ WORKSTATION MASTER STATE MACHINE & ORCHESTRATION MODULE FOR MICROPYTHON
# ==============================================================================
import time
from input_manager import (
    EVENT_NONE, EVENT_LEFT_TAP, EVENT_RIGHT_TAP, 
    EVENT_LEFT_DOUBLE_TAP, EVENT_RIGHT_DOUBLE_TAP,
    EVENT_LEFT_HOLD, EVENT_RIGHT_HOLD, EVENT_COMBO_PRESS
)
from sensors import sensor_manager
from pomodoro import pomo_engine
from theme import theme_manager

MODE_HOME  = 0
MODE_FOCUS = 1
MODE_ATMOS = 2
MODE_SYS   = 3

VIEW_PRESSURE    = "PRESSURE"
VIEW_TEMPERATURE = "TEMPERATURE"

class WorkstationManager:
    def __init__(self):
        self.current_mode = MODE_HOME
        self.atmos_view = VIEW_PRESSURE
        self.dim_focus_mode = False
        self.redraw_required = True
        self.boot_time_sec = time.time()
        self.start_ticks_ms = time.ticks_ms()

    def handle_input(self, event):
        if event == EVENT_NONE:
            return

        if event == EVENT_LEFT_TAP:
            # Single Tap Left: Cycle through the 4 executive cards
            self.current_mode = (self.current_mode + 1) % 4
            self.force_redraw()

        elif event == EVENT_RIGHT_TAP:
            # Single Tap Right: Context-sensitive primary action
            if self.current_mode == MODE_HOME:
                sensor_manager.toggle_units()
            elif self.current_mode == MODE_FOCUS:
                pomo_engine.toggle_start_pause()
            elif self.current_mode == MODE_ATMOS:
                self.atmos_view = VIEW_TEMPERATURE if self.atmos_view == VIEW_PRESSURE else VIEW_PRESSURE
            elif self.current_mode == MODE_SYS:
                theme_manager.cycle_theme()
            self.force_redraw()

        elif event == EVENT_LEFT_DOUBLE_TAP:
            # Double Tap Left: Instantly toggle Minimalist Night / Dim Blackout mode!
            self.dim_focus_mode = not self.dim_focus_mode
            print(f"[WORKSTATION] Double-tap triggered Dim Focus Blackout mode: {self.dim_focus_mode}")
            self.force_redraw()

        elif event == EVENT_RIGHT_DOUBLE_TAP:
            # Double Tap Right: Instantly cycle Themes (Nothing OS / Nord / Retro) from ANY screen!
            theme_manager.cycle_theme()
            print("[WORKSTATION] Double-tap cycled active workstation theme!")
            self.force_redraw()

        elif event == EVENT_RIGHT_HOLD:
            # Long Hold Right: Reset & Diagnostics gestures
            if self.current_mode == MODE_FOCUS:
                pomo_engine.reset()
            elif self.current_mode == MODE_ATMOS:
                sensor_manager.clear_history()
            elif self.current_mode == MODE_HOME:
                # Quick jump directly to 5-minute Focus Break
                self.current_mode = MODE_FOCUS
                pomo_engine.start_break_directly()
            elif self.current_mode == MODE_SYS:
                sensor_manager.poll_sensors()
            self.force_redraw()

        elif event == EVENT_LEFT_HOLD:
            # Long Hold Left: Shortcut jump back to Climate Home dashboard
            self.current_mode = MODE_HOME
            self.force_redraw()

        elif event == EVENT_COMBO_PRESS:
            # Simultaneous Dual Combo Press: Alternate shortcut for Dim Focus blackout mode
            self.dim_focus_mode = not self.dim_focus_mode
            print(f"[WORKSTATION] Combo Press set Dim Focus mode: {self.dim_focus_mode}")
            self.force_redraw()

    def get_mode_title(self):
        titles = {
            MODE_HOME:  "CLIMATE HUB",
            MODE_FOCUS: "POMODORO FOCUS",
            MODE_ATMOS: "ATMOS RADAR",
            MODE_SYS:   "CYBER DIAGNOSTIC"
        }
        return titles.get(self.current_mode, "STATION OS")

    def consume_redraw_flag(self):
        if self.redraw_required:
            self.redraw_required = False
            return True
        return False

    def force_redraw(self):
        self.redraw_required = True

    def get_uptime_formatted(self):
        elapsed = time.ticks_diff(time.ticks_ms(), self.start_ticks_ms) // 1000
        hours = elapsed // 3600
        mins = (elapsed % 3600) // 60
        secs = elapsed % 60
        return f"{hours:02d}:{mins:02d}:{secs:02d}"

# Global single instance of WorkstationManager
station_manager = WorkstationManager()
