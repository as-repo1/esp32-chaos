#!/usr/bin/env python3
"""
DeskHUD C3 - Linux Companion Daemon
Streams CPU, GPU, RAM, / & /home storage, network, PipeWire/PulseAudio FFT spectrum,
MPRIS2 media metadata, weather, and D-Bus desktop notifications to ESP32-C3 over
Wi-Fi UDP and/or USB Serial, and executes remote actions triggered from the C3.
"""

import argparse
import glob
import json
import math
import os
import queue
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys
import threading
import time
import urllib.request
from datetime import datetime

import psutil
import serial

UDP_PORT = 4210
SERIAL_BAUD = 115200

# 16 logarithmically-spaced center frequencies (Hz) for 16kHz audio FFT/Goertzel
BAND_FREQS = [
    55, 85, 125, 180, 250, 350, 500, 700,
    1000, 1400, 2000, 2800, 3800, 5000, 6200, 7400
]


def run_cmd(cmd, timeout=1.5):
    try:
        res = subprocess.run(
            cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
            text=True, timeout=timeout
        )
        if res.returncode == 0:
            return res.stdout.strip()
    except Exception:
        pass
    return ""


class HybridTransport:
    """Sends NDJSON packets over Wi-Fi UDP and/or USB Serial and receives actions."""

    def __init__(self, serial_port="auto", udp_host=None, on_action=None):
        self.serial_port_arg = serial_port
        self.udp_host_arg = udp_host
        self.on_action = on_action
        self.udp_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp_sock.settimeout(0.2)
        try:
            self.udp_sock.bind(("0.0.0.0", 0))
        except Exception:
            pass

        self.udp_target = None
        self.ser = None
        self.ser_lock = threading.Lock()
        self.stop_event = threading.Event()
        self._last_resolve = 0.0

    def _resolve_udp(self):
        if not self.udp_host_arg:
            return
        now = time.time()
        if self.udp_target and (now - self._last_resolve) < 30:
            return
        self._last_resolve = now
        try:
            ip = socket.gethostbyname(self.udp_host_arg)
            self.udp_target = (ip, UDP_PORT)
        except Exception:
            pass

    def _find_serial_port(self):
        if self.serial_port_arg and self.serial_port_arg != "none":
            if self.serial_port_arg != "auto":
                return self.serial_port_arg if os.path.exists(self.serial_port_arg) else None
            for pattern in ("/dev/ttyACM*", "/dev/ttyUSB*"):
                ports = sorted(glob.glob(pattern))
                if ports:
                    return ports[0]
        return None

    def _ensure_serial(self):
        if self.serial_port_arg == "none":
            return
        with self.ser_lock:
            if self.ser and self.ser.is_open:
                return
            port = self._find_serial_port()
            if port:
                try:
                    self.ser = serial.Serial(port, SERIAL_BAUD, timeout=0.05)
                    print(f"[DeskHUD] USB Serial connected: {port}", flush=True)
                except Exception:
                    self.ser = None

    def send(self, payload: dict):
        line = json.dumps(payload, separators=(",", ":")) + "\n"
        raw = line.encode("utf-8")

        self._resolve_udp()
        if self.udp_target:
            try:
                self.udp_sock.sendto(raw, self.udp_target)
            except Exception:
                pass

        with self.ser_lock:
            if self.ser and self.ser.is_open:
                try:
                    self.ser.write(raw)
                except Exception:
                    try:
                        self.ser.close()
                    except Exception:
                        pass
                    self.ser = None

    def start_readers(self):
        threading.Thread(target=self._serial_reader_loop, daemon=True).start()
        threading.Thread(target=self._udp_reader_loop, daemon=True).start()

    def _handle_line(self, line: str):
        line = line.strip()
        if not line.startswith("{"):
            return
        try:
            data = json.loads(line)
        except Exception:
            return
        if "cmd" in data and self.on_action:
            self.on_action(data)

    def _serial_reader_loop(self):
        buf = b""
        while not self.stop_event.is_set():
            self._ensure_serial()
            ser_ref = self.ser
            if not ser_ref:
                time.sleep(1.5)
                continue
            try:
                chunk = ser_ref.read(256)
                if chunk:
                    buf += chunk
                    while b"\n" in buf:
                        line, buf = buf.split(b"\n", 1)
                        self._handle_line(line.decode("utf-8", errors="ignore"))
                else:
                    time.sleep(0.02)
            except Exception:
                with self.ser_lock:
                    try:
                        if self.ser:
                            self.ser.close()
                    except Exception:
                        pass
                    self.ser = None
                time.sleep(1.0)

    def _udp_reader_loop(self):
        while not self.stop_event.is_set():
            try:
                data, addr = self.udp_sock.recvfrom(1024)
                if not self.udp_target:
                    self.udp_target = (addr[0], UDP_PORT)
                self._handle_line(data.decode("utf-8", errors="ignore"))
            except socket.timeout:
                continue
            except Exception:
                time.sleep(0.2)


class AudioSpectrumStreamer(threading.Thread):
    """Captures PipeWire/PulseAudio monitor audio via parec and computes 16-band Goertzel spectrum."""

    def __init__(self, transport: HybridTransport, stop_event: threading.Event):
        super().__init__(daemon=True)
        self.transport = transport
        self.stop_event = stop_event
        self.sample_rate = 16000
        self.n_samples = 256
        # Precompute Goertzel coefficients and Hann window
        self.window = [
            0.5 * (1.0 - math.cos(2.0 * math.pi * i / (self.n_samples - 1)))
            for i in range(self.n_samples)
        ]
        self.coeffs = [
            2.0 * math.cos(2.0 * math.pi * (f / self.sample_rate))
            for f in BAND_FREQS
        ]
        self.env = [0.0] * len(BAND_FREQS)

    def _get_monitor_source(self):
        sink = run_cmd(["pactl", "get-default-sink"])
        if sink:
            return f"{sink}.monitor"
        return "@DEFAULT_MONITOR@"

    def run(self):
        if not shutil.which("parec"):
            return
        chunk_bytes = self.n_samples * 2
        silent_frames = 0

        while not self.stop_event.is_set():
            monitor = self._get_monitor_source()
            proc = None
            try:
                proc = subprocess.Popen(
                    [
                        "parec", "--format=s16le", f"--rate={self.sample_rate}",
                        "--channels=1", "--latency-msec=25", "-d", monitor
                    ],
                    stdout=subprocess.PIPE,
                    stderr=subprocess.DEVNULL
                )
                while not self.stop_event.is_set():
                    raw = proc.stdout.read(chunk_bytes)
                    if not raw or len(raw) < chunk_bytes:
                        break
                    samples = struct.unpack(f"<{self.n_samples}h", raw)
                    # Normalize & apply Hann window
                    w_samples = [
                        (samples[i] / 32768.0) * self.window[i]
                        for i in range(self.n_samples)
                    ]

                    bands = []
                    total_e = 0.0
                    for b_idx, coeff in enumerate(self.coeffs):
                        q1 = 0.0
                        q2 = 0.0
                        for x in w_samples:
                            q0 = coeff * q1 - q2 + x
                            q2 = q1
                            q1 = q0
                        mag = math.sqrt(max(0.0, q1 * q1 + q2 * q2 - q1 * q2 * coeff))
                        # Log compression tuned for OLED bar heights 0..100
                        val = min(100.0, max(0.0, math.log1p(mag * 1.4) * 28.0))
                        # Smooth per-band envelope
                        if val > self.env[b_idx]:
                            self.env[b_idx] = self.env[b_idx] * 0.35 + val * 0.65
                        else:
                            self.env[b_idx] = self.env[b_idx] * 0.65 + val * 0.35
                        iv = int(self.env[b_idx])
                        bands.append(iv)
                        total_e += iv

                    energy = int(min(100, (total_e / len(BAND_FREQS)) * 1.3))
                    if energy > 2:
                        silent_frames = 0
                        self.transport.send({"t": "a", "b": bands, "e": energy})
                    else:
                        silent_frames += 1
                        if silent_frames <= 3:
                            self.transport.send({"t": "a", "b": [0] * 16, "e": 0})
                        else:
                            time.sleep(0.06)
            except Exception:
                pass
            finally:
                if proc:
                    try:
                        proc.terminate()
                        proc.wait(timeout=1)
                    except Exception:
                        pass
            time.sleep(1.5)


class NotificationListener(threading.Thread):
    """Monitors Linux D-Bus org.freedesktop.Notifications.Notify calls."""

    def __init__(self, transport: HybridTransport, stop_event: threading.Event):
        super().__init__(daemon=True)
        self.transport = transport
        self.stop_event = stop_event
        self.counter = 1

    def run(self):
        # Try Gio DBus Monitoring first (cleanest on Arch/EndeavourOS)
        try:
            import gi
            gi.require_version("Gio", "2.0")
            from gi.repository import Gio, GLib

            bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
            # Request monitor via BecomeMonitor on a private bus or dbus-monitor fallback
            # Using dbus-monitor is ultra-reliable across PipeWire/GNOME/KDE/dunst/swaync
            raise RuntimeError("prefer_dbus_monitor")
        except Exception:
            self._run_dbus_monitor()

    def _run_dbus_monitor(self):
        if not shutil.which("dbus-monitor"):
            return
        while not self.stop_event.is_set():
            proc = None
            try:
                proc = subprocess.Popen(
                    [
                        "dbus-monitor", "--session",
                        "interface='org.freedesktop.Notifications',member='Notify'"
                    ],
                    stdout=subprocess.PIPE,
                    stderr=subprocess.DEVNULL,
                    text=True
                )
                collecting = False
                strings = []
                for line in proc.stdout:
                    if self.stop_event.is_set():
                        break
                    s = line.strip()
                    if "member=Notify" in s:
                        collecting = True
                        strings = []
                        continue
                    if collecting:
                        if s.startswith("string "):
                            val = s[7:].strip()
                            if len(val) >= 2 and val.startswith('"') and val.endswith('"'):
                                val = val[1:-1]
                            strings.append(val)
                        elif s.startswith("method call ") or s.startswith("signal "):
                            collecting = False
                        # Notify args: app_name(0), icon(1), summary(2), body(3)
                        if len(strings) >= 4:
                            app = strings[0] or "Linux"
                            title = strings[2] or app
                            body = strings[3] or ""
                            self.counter += 1
                            self.transport.send({
                                "t": "n",
                                "id": self.counter,
                                "app": app[:20],
                                "title": title[:48],
                                "body": body[:96],
                                "ts": datetime.now().strftime("%H:%M")
                            })
                            collecting = False
                            strings = []
            except Exception:
                pass
            finally:
                if proc:
                    try:
                        proc.terminate()
                    except Exception:
                        pass
            time.sleep(2.0)


class DeskHudDaemon:
    def __init__(self, args):
        self.args = args
        self.stop_event = threading.Event()
        self.transport = HybridTransport(
            serial_port=args.port,
            udp_host=args.host,
            on_action=self.handle_pc_action
        )
        self.last_net = psutil.net_io_counters()
        self.last_net_t = time.time()
        self.ping_ms = 0
        self.weather_temp = None
        self.weather_code = 0

    def handle_pc_action(self, msg: dict):
        cmd = msg.get("cmd", "")
        arg1 = msg.get("arg1", "")
        arg2 = msg.get("arg2", "")
        print(f"[DeskHUD Action] {cmd} {arg1} {arg2}", flush=True)

        if cmd == "media":
            if arg1 == "toggle":
                subprocess.Popen(["playerctl", "play-pause"], stderr=subprocess.DEVNULL)
            elif arg1 == "next":
                subprocess.Popen(["playerctl", "next"], stderr=subprocess.DEVNULL)
            elif arg1 == "prev":
                subprocess.Popen(["playerctl", "previous"], stderr=subprocess.DEVNULL)

        elif cmd == "mic_mute":
            if shutil.which("wpctl"):
                subprocess.Popen(["wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", "toggle"], stderr=subprocess.DEVNULL)
            elif shutil.which("pactl"):
                subprocess.Popen(["pactl", "set-source-mute", "@DEFAULT_SOURCE@", "toggle"], stderr=subprocess.DEVNULL)

        elif cmd == "audio_switch":
            self._cycle_audio_sink()

        elif cmd == "action":
            if arg1 == "lock":
                subprocess.Popen(["loginctl", "lock-session"], stderr=subprocess.DEVNULL)
            elif arg1 == "screenshot":
                self._take_screenshot()
            elif arg1 == "custom":
                script = os.path.expanduser("~/.config/deskhud/custom_action.sh")
                if os.path.isfile(script) and os.access(script, os.X_OK):
                    subprocess.Popen([script])
                else:
                    subprocess.Popen(["notify-send", "DeskHUD C3", "Custom action triggered!"])

        elif cmd == "notify":
            title = arg1 or "DeskHUD C3"
            body = arg2 or ""
            subprocess.Popen(["notify-send", title, body], stderr=subprocess.DEVNULL)

    def _cycle_audio_sink(self):
        out = run_cmd(["pactl", "list", "short", "sinks"])
        sinks = [line.split("\t")[1] for line in out.splitlines() if "\t" in line]
        if len(sinks) < 2:
            return
        cur = run_cmd(["pactl", "get-default-sink"])
        try:
            nxt = sinks[(sinks.index(cur) + 1) % len(sinks)]
        except ValueError:
            nxt = sinks[0]
        subprocess.Popen(["pactl", "set-default-sink", nxt], stderr=subprocess.DEVNULL)
        subprocess.Popen(["notify-send", "Audio Output", nxt], stderr=subprocess.DEVNULL)

    def _take_screenshot(self):
        os.makedirs(os.path.expanduser("~/Pictures"), exist_ok=True)
        fname = os.path.expanduser(f"~/Pictures/deskhud_{datetime.now().strftime('%Y%m%d_%H%M%S')}.png")
        for tool_cmd in (["grim", fname], ["spectacle", "-b", "-n", "-o", fname], ["gnome-screenshot", "-f", fname], ["scrot", fname]):
            if shutil.which(tool_cmd[0]):
                subprocess.Popen(tool_cmd, stderr=subprocess.DEVNULL)
                return

    def _read_cpu_temp(self):
        try:
            temps = psutil.sensors_temperatures()
            for key in ("coretemp", "k10temp", "zenpower", "acpitz"):
                if key in temps and temps[key]:
                    return int(max(t.current for t in temps[key]))
        except Exception:
            pass
        return 0

    def _read_gpu_stats(self):
        # 1. NVIDIA if available
        if shutil.which("nvidia-smi"):
            out = run_cmd([
                "nvidia-smi",
                "--query-gpu=utilization.gpu,temperature.gpu,memory.used,memory.total,name",
                "--format=csv,noheader,nounits"
            ])
            if out:
                parts = [p.strip() for p in out.splitlines()[0].split(",")]
                if len(parts) >= 5:
                    used = float(parts[2] or 0)
                    tot = float(parts[3] or 1)
                    return int(float(parts[0])), int(float(parts[1])), int((used * 100.0) / tot), parts[4][:12]

        # 2. Intel (Iris Xe / Arc) or AMD DRM sysfs (zero root required)
        gpu_temp = 0
        gpu_pct = 0
        gpu_name = "Intel GPU"
        for card in sorted(glob.glob("/sys/class/drm/card[0-9]")):
            hwmons = glob.glob(f"{card}/device/hwmon/hwmon*/temp*_input")
            for hm in hwmons:
                try:
                    t = int(open(hm).read().strip()) // 1000
                    if t > gpu_temp:
                        gpu_temp = t
                except Exception:
                    pass
            # Estimate GPU activity from GT frequency scaling if exposed
            cur_f = f"{card}/gt_cur_freq_mhz"
            max_f = f"{card}/gt_max_freq_mhz"
            min_f = f"{card}/gt_RPn_freq_mhz"
            if not os.path.exists(cur_f):
                cur_f = f"{card}/gt/gt0/rps_cur_freq_mhz"
                max_f = f"{card}/gt/gt0/rps_max_freq_mhz"
                min_f = f"{card}/gt/gt0/rps_RPn_freq_mhz"
            if os.path.exists(cur_f) and os.path.exists(max_f):
                try:
                    c = float(open(cur_f).read().strip())
                    mx = float(open(max_f).read().strip())
                    mn = float(open(min_f).read().strip()) if os.path.exists(min_f) else 0.0
                    if mx > mn:
                        pct = int(max(0, min(100, ((c - mn) / (mx - mn)) * 100.0)))
                        gpu_pct = max(gpu_pct, pct)
                except Exception:
                    pass
            # AMD GPU busy percent
            amd_busy = f"{card}/device/gpu_busy_percent"
            if os.path.exists(amd_busy):
                try:
                    gpu_pct = max(gpu_pct, int(open(amd_busy).read().strip()))
                    gpu_name = "AMD GPU"
                except Exception:
                    pass

        return gpu_pct, gpu_temp, 0, gpu_name

    def _get_local_ip(self):
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.connect(("1.1.1.1", 80))
            ip = s.getsockname()[0]
            s.close()
            return ip
        except Exception:
            return "127.0.0.1"

    def _collect_system(self):
        cpu = int(psutil.cpu_percent(interval=None))
        cpu_t = self._read_cpu_temp()
        vm = psutil.virtual_memory()
        ram_pct = int(vm.percent)
        ram_u = round(vm.used / (1024 ** 3), 1)
        ram_t = round(vm.total / (1024 ** 3), 1)

        gpu, gpu_t, vram, gpu_n = self._read_gpu_stats()

        d_root = psutil.disk_usage("/")
        try:
            d_home = psutil.disk_usage("/home")
        except Exception:
            d_home = d_root

        now_t = time.time()
        net = psutil.net_io_counters()
        dt = max(0.1, now_t - self.last_net_t)
        rx_kbps = round(((net.bytes_recv - self.last_net.bytes_recv) / 1024.0) / dt, 1)
        tx_kbps = round(((net.bytes_sent - self.last_net.bytes_sent) / 1024.0) / dt, 1)
        self.last_net = net
        self.last_net_t = now_t

        if_names = psutil.net_if_addrs().keys()
        vpn = 1 if any(n.startswith(("tun", "wg", "proton", "tailscale", "ppp")) for n in if_names) else 0
        ssid = run_cmd(["iwgetid", "-r"]) or ""

        # Top 3 processes by CPU
        procs = []
        for p in psutil.process_iter(["name", "cpu_percent"]):
            try:
                procs.append((p.info["cpu_percent"] or 0.0, p.info["name"] or "?"))
            except Exception:
                pass
        procs.sort(reverse=True)
        top = [f"{name[:12]} {pct:.0f}%" for pct, name in procs[:3]]

        now_dt = datetime.now()
        payload = {
            "t": "s",
            "cpu": cpu,
            "cpu_t": cpu_t,
            "ram": ram_pct,
            "ram_u": ram_u,
            "ram_t": ram_t,
            "gpu": gpu,
            "gpu_t": gpu_t,
            "vram": vram,
            "gpu_n": gpu_n,
            "d_root": int(d_root.percent),
            "d_root_f": int(d_root.free // (1024 ** 3)),
            "d_root_t": int(d_root.total // (1024 ** 3)),
            "d_home": int(d_home.percent),
            "d_home_f": int(d_home.free // (1024 ** 3)),
            "d_home_t": int(d_home.total // (1024 ** 3)),
            "rx": rx_kbps,
            "tx": tx_kbps,
            "ip": self._get_local_ip(),
            "ssid": ssid[:16],
            "vpn": vpn,
            "ping": self.ping_ms,
            "top": top,
            "clk": now_dt.strftime("%H:%M"),
            "sec": now_dt.strftime("%S"),
            "date": now_dt.strftime("%a %b %d"),
        }
        if self.weather_temp is not None:
            payload["w_t"] = self.weather_temp
            payload["w_c"] = self.weather_code
        return payload

    def _collect_media(self):
        status_str = run_cmd(["playerctl", "status"])
        st = 1 if status_str == "Playing" else (2 if status_str == "Paused" else 0)
        title = "Nothing Playing"
        artist = "Idle"
        pos = 0
        dur = 0

        if st > 0:
            meta = run_cmd([
                "playerctl", "metadata", "--format",
                "{{title}}\t{{artist}}\t{{position}}\t{{mpris:length}}"
            ])
            parts = meta.split("\t")
            if len(parts) >= 1 and parts[0]:
                title = parts[0][:48]
            if len(parts) >= 2 and parts[1]:
                artist = parts[1][:36]
            if len(parts) >= 3 and parts[2].isdigit():
                pos = int(int(parts[2]) / 1_000_000)
            if len(parts) >= 4 and parts[3].isdigit():
                dur = int(int(parts[3]) / 1_000_000)

        vol = 50
        mute = 0
        if shutil.which("wpctl"):
            v_out = run_cmd(["wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@"])
            m = re.search(r"([0-9]+\.[0-9]+)", v_out)
            if m:
                vol = int(min(100, float(m.group(1)) * 100))
            m_out = run_cmd(["wpctl", "get-volume", "@DEFAULT_AUDIO_SOURCE@"])
            if "[MUTED]" in m_out:
                mute = 1

        return {
            "t": "m",
            "st": st,
            "title": title,
            "artist": artist,
            "pos": pos,
            "dur": dur,
            "vol": vol,
            "mute": mute,
        }

    def _bg_ping_weather_loop(self):
        last_weather = 0.0
        while not self.stop_event.is_set():
            # Ping 1.1.1.1 every 10s
            p_out = run_cmd(["ping", "-c", "1", "-W", "1", "1.1.1.1"], timeout=2.0)
            m = re.search(r"time=([0-9.]+)", p_out)
            if m:
                self.ping_ms = int(float(m.group(1)))

            # Fetch weather via Open-Meteo every 20 minutes
            if time.time() - last_weather > 1200:
                try:
                    geo = json.loads(urllib.request.urlopen("http://ip-api.com/json/?fields=lat,lon", timeout=4).read())
                    lat, lon = geo["lat"], geo["lon"]
                    w_url = f"https://api.open-meteo.com/v1/forecast?latitude={lat}&longitude={lon}&current=temperature_2m,weather_code"
                    w = json.loads(urllib.request.urlopen(w_url, timeout=4).read())
                    cur = w["current"]
                    self.weather_temp = int(round(cur["temperature_2m"]))
                    wc = int(cur["weather_code"])
                    self.weather_code = 0 if wc <= 1 else (1 if wc <= 48 else (2 if wc <= 82 else 3))
                    last_weather = time.time()
                except Exception:
                    pass

            for _ in range(10):
                if self.stop_event.is_set():
                    break
                time.sleep(1.0)

    def run(self):
        psutil.cpu_percent(interval=None)
        self.transport.start_readers()
        AudioSpectrumStreamer(self.transport, self.stop_event).start()
        NotificationListener(self.transport, self.stop_event).start()
        threading.Thread(target=self._bg_ping_weather_loop, daemon=True).start()

        print(f"[DeskHUD] Daemon running (port={self.args.port}, udp_host={self.args.host})", flush=True)
        tick = 0
        while not self.stop_event.is_set():
            try:
                self.transport.send(self._collect_media())
                if tick % 2 == 0:
                    self.transport.send(self._collect_system())
                tick += 1
            except Exception as e:
                print(f"[DeskHUD] Loop error: {e}", file=sys.stderr)
            time.sleep(0.5)


def main():
    parser = argparse.ArgumentParser(description="DeskHUD C3 Linux Companion Daemon")
    parser.add_argument("--port", default="auto", help="Serial port (/dev/ttyACM0, auto, or none)")
    parser.add_argument("--host", default="deskhud.local", help="ESP32-C3 IP or mDNS hostname for Wi-Fi UDP")
    args = parser.parse_args()

    daemon = DeskHudDaemon(args)

    def stop_handler(_sig, _frame):
        daemon.stop_event.set()
        sys.exit(0)

    signal.signal(signal.SIGINT, stop_handler)
    signal.signal(signal.SIGTERM, stop_handler)
    daemon.run()


if __name__ == "__main__":
    main()
