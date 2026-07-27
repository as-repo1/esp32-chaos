# ==============================================================================
# 🎛️ DEBOUNCED MECHANICAL SWITCH INPUT GESTURE SCANNER FOR MICROPYTHON
# Supports Single Tap, Double Tap, Long Hold (>600ms), and Dual Switch Combo!
# ==============================================================================
import time
from machine import Pin
import config

EVENT_NONE             = "NONE"
EVENT_LEFT_TAP         = "LEFT_TAP"
EVENT_RIGHT_TAP        = "RIGHT_TAP"
EVENT_LEFT_DOUBLE_TAP  = "LEFT_DOUBLE_TAP"
EVENT_RIGHT_DOUBLE_TAP = "RIGHT_DOUBLE_TAP"
EVENT_LEFT_HOLD        = "LEFT_HOLD"
EVENT_RIGHT_HOLD       = "RIGHT_HOLD"
EVENT_COMBO_PRESS      = "COMBO_PRESS"

DOUBLE_TAP_TIMEOUT_MS  = 250  # 250ms window to detect a consecutive second tap

class InputManager:
    def __init__(self):
        self.pin_left = Pin(config.SWITCH_LEFT_PIN, Pin.IN, Pin.PULL_UP)
        self.pin_right = Pin(config.SWITCH_RIGHT_PIN, Pin.IN, Pin.PULL_UP)
        
        self.last_left_read = 1
        self.last_right_read = 1
        
        self.left_state = 1
        self.right_state = 1
        
        self.left_debounce_ms = 0
        self.right_debounce_ms = 0
        
        self.left_press_start = 0
        self.right_press_start = 0
        
        self.left_hold_fired = False
        self.right_hold_fired = False
        self.combo_fired = False
        
        # Buffer trackers for Double-Tap window
        self.left_waiting_double = False
        self.left_release_time = 0
        self.right_waiting_double = False
        self.right_release_time = 0
        
        self.total_keypresses = 0

    def update(self):
        now = time.ticks_ms()
        read_left = self.pin_left.value()
        read_right = self.pin_right.value()
        
        event = EVENT_NONE

        # --- Check Expired Double-Tap Windows (Release buffered Single Taps) ---
        if self.left_waiting_double and time.ticks_diff(now, self.left_release_time) >= DOUBLE_TAP_TIMEOUT_MS:
            self.left_waiting_double = False
            return EVENT_LEFT_TAP

        if self.right_waiting_double and time.ticks_diff(now, self.right_release_time) >= DOUBLE_TAP_TIMEOUT_MS:
            self.right_waiting_double = False
            return EVENT_RIGHT_TAP

        # --- Debounce & Process Left Switch ---
        if read_left != self.last_left_read:
            self.left_debounce_ms = now
        self.last_left_read = read_left

        if time.ticks_diff(now, self.left_debounce_ms) >= config.DEBOUNCE_MS:
            if read_left != self.left_state:
                self.left_state = read_left
                if self.left_state == 0: # Pressed Down
                    self.left_press_start = now
                    self.left_hold_fired = False
                    self.total_keypresses += 1
                    if self.left_waiting_double:
                        # Second press within 250ms -> Fire DOUBLE TAP!
                        self.left_waiting_double = False
                        self.left_hold_fired = True # Prevent hold trigger from second tap
                        print("[INPUT] Left Switch Double-Tap Gesture Detected!")
                        return EVENT_LEFT_DOUBLE_TAP
                else: # Released Up
                    if not self.left_hold_fired and not self.combo_fired:
                        # Enter double-tap detection window
                        self.left_waiting_double = True
                        self.left_release_time = now
                    self.combo_fired = False

        # --- Debounce & Process Right Switch ---
        if read_right != self.last_right_read:
            self.right_debounce_ms = now
        self.last_right_read = read_right

        if time.ticks_diff(now, self.right_debounce_ms) >= config.DEBOUNCE_MS:
            if read_right != self.right_state:
                self.right_state = read_right
                if self.right_state == 0: # Pressed Down
                    self.right_press_start = now
                    self.right_hold_fired = False
                    self.total_keypresses += 1
                    if self.right_waiting_double:
                        # Second press within 250ms -> Fire DOUBLE TAP!
                        self.right_waiting_double = False
                        self.right_hold_fired = True
                        print("[INPUT] Right Switch Double-Tap Gesture Detected!")
                        return EVENT_RIGHT_DOUBLE_TAP
                else: # Released Up
                    if not self.right_hold_fired and not self.combo_fired:
                        self.right_waiting_double = True
                        self.right_release_time = now
                    self.combo_fired = False

        # --- Simultaneous Dual Switch Combo Press ---
        if self.left_state == 0 and self.right_state == 0 and not self.combo_fired:
            overlap = min(time.ticks_diff(now, self.left_press_start), time.ticks_diff(now, self.right_press_start))
            if overlap >= 200:
                self.combo_fired = True
                self.left_hold_fired = True
                self.right_hold_fired = True
                self.left_waiting_double = False
                self.right_waiting_double = False
                print("[INPUT] Dual Switch Combo Gesture Detected!")
                return EVENT_COMBO_PRESS

        # --- Long Hold Gestures (>600ms) ---
        if self.left_state == 0 and not self.left_hold_fired and not self.combo_fired:
            if time.ticks_diff(now, self.left_press_start) >= config.HOLD_MS:
                self.left_hold_fired = True
                self.left_waiting_double = False
                event = EVENT_LEFT_HOLD

        if self.right_state == 0 and not self.right_hold_fired and not self.combo_fired:
            if time.ticks_diff(now, self.right_press_start) >= config.HOLD_MS:
                self.right_hold_fired = True
                self.right_waiting_double = False
                event = EVENT_RIGHT_HOLD

        return event

# Global single instance of InputManager
input_manager = InputManager()
