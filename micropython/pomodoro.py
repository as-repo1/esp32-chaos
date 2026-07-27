# ==============================================================================
# ⏱️ POMODORO DEEP FOCUS COUNTDOWN ENGINE FOR MICROPYTHON
# ==============================================================================
import time

STATE_READY     = "READY"
STATE_FOCUSING  = "FOCUSING"
STATE_PAUSED    = "PAUSED"
STATE_BREAK     = "BREAK"

FOCUS_DURATION_SEC = 25 * 60  # 25 Minutes Deep Focus Interval
BREAK_DURATION_SEC = 5 * 60   # 5 Minutes Rest & Recuperate

class PomodoroEngine:
    def __init__(self):
        self.state = STATE_READY
        self.total_seconds = FOCUS_DURATION_SEC
        self.remaining_seconds = FOCUS_DURATION_SEC
        self.completed_sessions = 0
        self.alert_active = False
        self._last_tick_ms = time.ticks_ms()

    def update(self):
        if self.state not in (STATE_FOCUSING, STATE_BREAK):
            return False

        now = time.ticks_ms()
        diff_ms = time.ticks_diff(now, self._last_tick_ms)
        if diff_ms >= 1000:
            secs_passed = diff_ms // 1000
            self._last_tick_ms = time.ticks_add(self._last_tick_ms, secs_passed * 1000)
            
            if self.remaining_seconds >= secs_passed:
                self.remaining_seconds -= secs_passed
            else:
                self.remaining_seconds = 0

            if self.remaining_seconds == 0:
                self.alert_active = True
                if self.state == STATE_FOCUSING:
                    self.completed_sessions += 1
                    print(f"[POMODORO] Focus Session Complete! Total sessions today: {self.completed_sessions}")
                    self.state = STATE_BREAK
                    self.total_seconds = BREAK_DURATION_SEC
                    self.remaining_seconds = BREAK_DURATION_SEC
                else:
                    print(f"[POMODORO] Break Complete. Ready for next sprint.")
                    self.state = STATE_READY
                    self.total_seconds = FOCUS_DURATION_SEC
                    self.remaining_seconds = FOCUS_DURATION_SEC
            return True # State or digits changed -> UI Redraw Required
        return False

    def toggle_start_pause(self):
        self.alert_active = False
        if self.state == STATE_READY:
            self.state = STATE_FOCUSING
            self._last_tick_ms = time.ticks_ms()
            print("[POMODORO] Started 25-Minute Focus Session.")
        elif self.state in (STATE_FOCUSING, STATE_BREAK):
            self.state = STATE_PAUSED
            print("[POMODORO] Countdown Paused.")
        elif self.state == STATE_PAUSED:
            self.state = STATE_FOCUSING
            self._last_tick_ms = time.ticks_ms()
            print("[POMODORO] Countdown Resumed.")

    def reset(self):
        self.state = STATE_READY
        self.total_seconds = FOCUS_DURATION_SEC
        self.remaining_seconds = FOCUS_DURATION_SEC
        self.alert_active = False
        print("[POMODORO] Timer reset to 25:00.")

    def start_break_directly(self):
        self.state = STATE_BREAK
        self.total_seconds = BREAK_DURATION_SEC
        self.remaining_seconds = BREAK_DURATION_SEC
        self._last_tick_ms = time.ticks_ms()
        self.alert_active = False
        print("[POMODORO] Manual jump to 5-minute break.")

    def get_formatted_time(self):
        mins = self.remaining_seconds // 60
        secs = self.remaining_seconds % 60
        return f"{mins:02d}:{secs:02d}"

    def get_progress_ratio(self):
        if self.total_seconds <= 0:
            return 0.0
        elapsed = self.total_seconds - self.remaining_seconds
        ratio = elapsed / self.total_seconds
        return min(max(ratio, 0.0), 1.0)

    def is_running(self):
        return self.state in (STATE_FOCUSING, STATE_BREAK)

# Global single instance of PomodoroEngine
pomo_engine = PomodoroEngine()
