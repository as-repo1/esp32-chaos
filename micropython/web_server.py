# ==============================================================================
# 🌐 NON-BLOCKING ASYNCHRONOUS WEB COMPANION SERVER FOR MICROPYTHON
# ==============================================================================
import socket
import json
import gc
from sensors import sensor_manager
from pomodoro import pomo_engine
from workstation import station_manager
from input_manager import input_manager, EVENT_LEFT_TAP
from theme import theme_manager, THEME_NOTHING, THEME_DARK_NORD, THEME_RETRO
import boot

class WebServer:
    def __init__(self, port=80):
        self.port = port
        self.sock = None
        self.start_server()

    def start_server(self):
        try:
            self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            self.sock.bind(('0.0.0.0', self.port))
            self.sock.listen(3)
            self.sock.setblocking(False)
            print(f"[WEB] Non-blocking HTTP companion dashboard active on port {self.port}")
        except Exception as e:
            print(f"[WARNING] Could not bind HTTP server: {e}")
            self.sock = None

    def poll(self):
        if not self.sock:
            return
        try:
            client, addr = self.sock.accept()
            client.settimeout(0.4) # Short non-blocking read timeout
            self.handle_client(client)
        except OSError:
            pass # No incoming connections -> resume main MCU loop immediately

    def handle_client(self, client):
        try:
            request = client.recv(1024).decode('utf-8', 'ignore')
            if not request:
                client.close()
                return

            lines = request.split('\r\n')
            req_line = lines[0] if len(lines) > 0 else ""

            if "GET /api/status" in req_line:
                self.send_status(client)
            elif "GET /api/action?cmd=" in req_line:
                self.handle_action(client, req_line)
            elif "GET / " in req_line or "GET /index.html" in req_line:
                self.send_html(client)
            else:
                client.send(b"HTTP/1.1 404 Not Found\r\n\r\n404 Not Found")
        except Exception:
            pass
        finally:
            try:
                client.close()
            except Exception:
                pass

    def send_status(self, client):
        pal = theme_manager.get_palette()
        data = {
            "temperature": sensor_manager.get_temperature(),
            "temp_unit": sensor_manager.get_temp_unit_symbol(),
            "humidity": sensor_manager.get_humidity(),
            "pressure": sensor_manager.get_pressure_hpa(),
            "forecast": sensor_manager.get_forecast_string().strip(),
            "mode": station_manager.get_mode_title(),
            "pomo_state": pomo_engine.state,
            "pomo_time": pomo_engine.get_formatted_time(),
            "pomo_progress": round(pomo_engine.get_progress_ratio(), 2),
            "sessions": pomo_engine.completed_sessions,
            "uptime": station_manager.get_uptime_formatted(),
            "ram_kb": gc.mem_free() // 1024,
            "net_mode": boot.network_mode,
            "keypresses": input_manager.total_keypresses,
            "theme_name": pal.name,
            "theme_class": pal.css_class
        }
        json_str = json.dumps(data)
        header = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n"
        client.send((header + json_str).encode('utf-8'))

    def handle_action(self, client, req_line):
        try:
            cmd = req_line.split("cmd=")[1].split(" ")[0].split("&")[0]
            if cmd == "toggle_pomo":
                pomo_engine.toggle_start_pause()
            elif cmd == "reset_pomo":
                pomo_engine.reset()
            elif cmd == "toggle_units":
                sensor_manager.toggle_units()
            elif cmd == "cycle_mode":
                station_manager.handle_input(EVENT_LEFT_TAP)
            elif cmd == "set_theme_nothing":
                theme_manager.set_theme(THEME_NOTHING)
            elif cmd == "set_theme_nord":
                theme_manager.set_theme(THEME_DARK_NORD)
            elif cmd == "set_theme_retro":
                theme_manager.set_theme(THEME_RETRO)
            elif cmd == "cycle_theme":
                theme_manager.cycle_theme()
            station_manager.force_redraw()
            
            resp = f"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nAction Executed: {cmd}"
            client.send(resp.encode('utf-8'))
        except Exception:
            client.send(b"HTTP/1.1 400 Bad Request\r\n\r\nInvalid Action Command")

    def send_html(self, client):
        try:
            client.send(b"HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n")
            with open("index.html", "r") as f:
                while True:
                    chunk = f.read(512)
                    if not chunk:
                        break
                    client.send(chunk.encode('utf-8'))
        except Exception:
            client.send(b"HTTP/1.1 404 Not Found\r\n\r\nindex.html not found on device flash memory.")

# Global single instance of WebServer
web_server = WebServer(80)
