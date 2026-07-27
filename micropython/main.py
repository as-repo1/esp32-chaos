# ==============================================================================
# 🚀 MASTER EVENT LOOP FOR NOTHING OS ESP32 MICROPYTHON WORKSTATION
# ==============================================================================
import time
import gc
import boot
from input_manager import input_manager, EVENT_NONE
from workstation import station_manager
from sensors import sensor_manager
from pomodoro import pomo_engine
from displays import display_manager
from web_server import web_server

def main():
    print("[MAIN] Entering 100Hz Non-Blocking Master Event Loop...")
    gc.collect()
    
    last_oled_tick = 0

    while True:
        try:
            # 1. 🎛️ Scan Mechanical Switch Input Gestures (100Hz responsiveness)
            event = input_manager.update()
            if event != EVENT_NONE:
                print(f"[EVENT] Processed switch gesture: {event}")
                station_manager.handle_input(event)

            # 2. ⏱️ Update Pomodoro Countdown Engine
            if pomo_engine.update():
                station_manager.force_redraw()

            # 3. 🌍 Poll Ambient DHT11 & BMP180 Sensors (Every 2 seconds)
            if sensor_manager.update():
                station_manager.force_redraw()

            # 4. 🖥️ Render Zero-Flicker TFT Executive Screen
            display_manager.render_tft(boot.ip_address, input_manager.total_keypresses)

            # 5. 📟 Update OLED Telemetry Banner (Every 1000ms)
            now = time.ticks_ms()
            if time.ticks_diff(now, last_oled_tick) >= 1000:
                last_oled_tick = now
                display_manager.render_oled(boot.ip_address, input_manager.total_keypresses)
                gc.collect() # Periodic garbage collection to maintain optimal RAM

            # 6. 🌐 Service Asynchronous Non-Blocking HTTP Web Companion Client Requests
            web_server.poll()

            # 7. ⚡ MCU Pace Regulator (10ms pause prevents thermal throttling & maintains high responsiveness)
            time.sleep_ms(10)

        except KeyboardInterrupt:
            print("[MAIN] Program terminated by user via REPL.")
            break
        except Exception as e:
            print(f"[ERROR] Exception in main loop: {e}")
            time.sleep_ms(500) # Recovery debounce before resuming operation

if __name__ == "__main__":
    main()
