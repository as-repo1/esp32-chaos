#!/usr/bin/env python3
"""
Chaos Light — Screen Ambilight Bridge (Browser Localhost Studio + Native Desktop DDP)

Why this exists:
  Browsers block screen sharing (getDisplayMedia) on plain LAN HTTP IPs like
  http://192.168.1.38/, but allow it on http://localhost:8765/.

Usage:
  1) Browser Screen Share Studio (zero extra packages needed):
       python3 tools/ambilight_bridge.py --ip 192.168.1.38
     Then open http://localhost:8765/ -> Sync -> Screen Ambilight -> Start!

  2) Zero-Browser Native Desktop Ambilight (streams DDP UDP 4048 at 30 FPS):
       pip install mss pillow   # optional fast capture
       python3 tools/ambilight_bridge.py --ip 192.168.1.38 --desktop
"""

import argparse
import http.server
import json
import os
import socket
import socketserver
import sys
import time
import urllib.request
import webbrowser

DDP_PORT = 4048
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
WEB_UI_PATH = os.path.join(os.path.dirname(SCRIPT_DIR), "web_ui.html")
_DIRECT = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def discover_esp_ip(explicit_ip):
    candidates = [explicit_ip] if explicit_ip else []
    candidates += ["wled.local", "chaos-light.local", "192.168.1.38", "192.168.4.1"]
    for host in candidates:
        if not host:
            continue
        for endpoint in ("/json/info", "/api/status"):
            try:
                with _DIRECT.open(f"http://{host}{endpoint}", timeout=1.2) as r:
                    if r.status == 200:
                        return host
            except Exception:
                pass
    return explicit_ip or "wled.local"


def make_proxy_handler(esp_host):
    class ProxyHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def _forward(self, method="GET"):
            target = f"http://{esp_host}{self.path}"
            length = int(self.headers.get("Content-Length", 0) or 0)
            body = self.rfile.read(length) if length > 0 else None
            req = urllib.request.Request(target, data=body, method=method)
            if "Content-Type" in self.headers:
                req.add_header("Content-Type", self.headers["Content-Type"])
            try:
                with _DIRECT.open(req, timeout=3.0) as resp:
                    data = resp.read()
                    self.send_response(resp.status)
                    self.send_header("Content-Type", resp.headers.get("Content-Type", "application/json"))
                    self.send_header("Content-Length", str(len(data)))
                    self.end_headers()
                    self.wfile.write(data)
            except Exception as exc:
                msg = json.dumps({"ok": False, "err": str(exc)}).encode()
                self.send_response(502)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(msg)))
                self.end_headers()
                self.wfile.write(msg)

        def do_GET(self):
            if self.path == "/" or self.path.startswith("/?"):
                html = open(WEB_UI_PATH, "r", encoding="utf-8").read()
                inject = f'<script>window.ESP_HOST="{esp_host}";</script></head>'
                html = html.replace("</head>", inject, 1).encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(html)))
                self.end_headers()
                self.wfile.write(html)
            else:
                self._forward("GET")

        def do_POST(self):
            self._forward("POST")

    return ProxyHandler


def sample_rect_rgb(pixels, w, h, x0, x1, y0, y1, boost):
    x0, x1 = max(0, int(x0)), min(w, int(x1))
    y0, y1 = max(0, int(y0)), min(h, int(y1))
    sr = sg = sb = wsum = 0.0
    dr = dg = db = dcnt = 0
    for y in range(y0, y1):
        row = y * w
        for x in range(x0, x1):
            r, g, b = pixels[row + x][:3]
            dr += r
            dg += g
            db += b
            dcnt += 1
            hi = max(r, g, b)
            lo = min(r, g, b)
            if hi > 18:
                wt = 1.0 + ((hi - lo) / 48.0)
                sr += r * wt
                sg += g * wt
                sb += b * wt
                wsum += wt
    if wsum > 0:
        r, g, b = sr / wsum, sg / wsum, sb / wsum
    elif dcnt:
        r, g, b = dr / dcnt, dg / dcnt, db / dcnt
    else:
        return (0, 0, 0)
    avg = (r + g + b) / 3.0
    return (
        max(0, min(255, int(avg + (r - avg) * boost))),
        max(0, min(255, int(avg + (g - avg) * boost))),
        max(0, min(255, int(avg + (b - avg) * boost))),
    )


def mix_rgb(c1, c2, t):
    t = max(0.0, min(1.0, t))
    return (
        int(c1[0] * (1.0 - t) + c2[0] * t),
        int(c1[1] * (1.0 - t) + c2[1] * t),
        int(c1[2] * (1.0 - t) + c2[2] * t),
    )


def send_ddp_frame(sock, ip, rgb_bytes):
    hdr = bytearray(10)
    hdr[0] = 0x41  # VER=1 + PUSH
    hdr[3] = 1     # ID=1
    n = len(rgb_bytes)
    hdr[8] = (n >> 8) & 0xFF
    hdr[9] = n & 0xFF
    sock.sendto(bytes(hdr) + bytes(rgb_bytes), (ip, DDP_PORT))


def run_desktop_ambilight(esp_host, fps):
    from PIL import Image
    import io, shutil, subprocess

    sct = None
    use_grim = False
    if os.environ.get("WAYLAND_DISPLAY") and shutil.which("grim"):
        use_grim = True
        print("[Capture] Using native Wayland grim capture", flush=True)
    else:
        try:
            import mss
            sct = mss.mss()
            print("[Capture] Using high-speed MSS desktop capture", flush=True)
        except ImportError:
            print("[Capture] mss not found; using PIL.ImageGrab (tip: pip install mss pillow)", flush=True)

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    esp_ip = socket.gethostbyname(esp_host)
    prev = []
    cfg = {}
    last_cfg = 0.0
    frame_dt = 1.0 / max(5, min(60, fps))
    print(f"[DDP] Streaming Monitor Ambilight -> {esp_ip}:{DDP_PORT} (Ctrl+C to stop)", flush=True)

    try:
        while True:
            t0 = time.time()
            if t0 - last_cfg > 2.0:
                last_cfg = t0
                fetched = False
                for endpoint in ("/json", "/api/status"):
                    try:
                        with _DIRECT.open(f"http://{esp_host}{endpoint}", timeout=0.8) as r:
                            data = json.loads(r.read().decode())
                            if "info" in data and isinstance(data["info"], dict):
                                co_data = (data.get("state") or {}).get("ChaosOLED") or {}
                                cfg = dict(co_data)
                                cfg["count"] = int((data["info"].get("leds") or {}).get("count", 59))
                            else:
                                cfg = data
                            fetched = True
                            break
                    except Exception:
                        pass
                if not fetched and not cfg:
                    cfg = {"count": 59}

            count = int(cfg.get("count", 59))
            ms = max(0, min(count - 1, int(cfg.get("monS", 1)) - 1))
            me = max(ms, min(count - 1, int(cfg.get("monE", count)) - 1))
            mon_len = max(1, me - ms + 1)
            mon_flip = bool(cfg.get("monFlip", False))
            z_mode = int(cfg.get("ambZ", 3))
            bg_mode = int(cfg.get("ambBgM", 0))
            bg_rgb = (int(cfg.get("ambBgR", 255)), int(cfg.get("ambBgG", 165)), int(cfg.get("ambBgB", 80)))
            bg_scale = int(cfg.get("ambBgBri", 75)) / 100.0
            alpha = int(cfg.get("ambSm", 45)) / 100.0
            amb_crop = bool(cfg.get("ambCrop", True))
            if amb_crop:
                alpha = max(alpha, 0.55)
            boost = int(cfg.get("ambBst", 135)) / 100.0

            if use_grim:
                raw = subprocess.check_output(["grim", "-t", "ppm", "-"])
                im = Image.open(io.BytesIO(raw)).convert("RGB")
            elif sct is not None:
                shot = sct.grab(sct.monitors[1])
                im = Image.frombytes("RGB", shot.size, shot.bgra, "raw", "BGRX")
            else:
                from PIL import ImageGrab
                im = ImageGrab.grab().convert("RGB")

            im_small = im.resize((64, 36), Image.Resampling.BILINEAR)
            pixels = list(im_small.getdata())

            y0, y1 = 4, 32
            if amb_crop:
                y0, y1 = 0, 36
                def _row_luma(yy):
                    row = yy * 64
                    return sum(max(pixels[row + xx][:3]) for xx in range(8, 56, 2)) / 24.0
                while y0 < 12 and _row_luma(y0) < 15.0:
                    y0 += 1
                while y1 > 24 and _row_luma(y1 - 1) < 15.0:
                    y1 -= 1
                if y1 - y0 < 12:
                    y0, y1 = 2, 34
            ch = y1 - y0
            y_mid_end = y0 + max(6, int(round(ch * 0.65)))

            c_all = sample_rect_rgb(pixels, 64, 36, 4, 60, y0, y1, boost)
            c_l = sample_rect_rgb(pixels, 64, 36, 0, 22, y0, y1, boost)
            c_c = sample_rect_rgb(pixels, 64, 36, 20, 44, y0, y_mid_end, boost)
            c_r = sample_rect_rgb(pixels, 64, 36, 42, 64, y0, y1, boost)

            if len(prev) != count * 3:
                prev = [0.0] * (count * 3)
            out = bytearray(count * 3)

            for i in range(count):
                if ms <= i <= me:
                    u = (i - ms) / (mon_len - 1) if mon_len > 1 else 0.5
                    if mon_flip:
                        u = 1.0 - u
                    if z_mode == 1:
                        rgb = c_all
                    elif z_mode == 2:
                        rgb = mix_rgb(c_l, c_r, (u - 0.15) / 0.7)
                    elif z_mode == 3:
                        rgb = mix_rgb(c_l, c_c, u * 2.0) if u < 0.5 else mix_rgb(c_c, c_r, (u - 0.5) * 2.0)
                    elif z_mode == 4:
                        x = min(60, int(u * 60))
                        rgb = sample_rect_rgb(pixels, 64, 36, x, x + 4, y0, y1, boost)
                    else:
                        if u < 0.25:
                            y = max(y0, min(y1 - 6, int(y0 + (1.0 - u / 0.25) * max(1, ch - 6))))
                            rgb = sample_rect_rgb(pixels, 64, 36, 0, 12, y, y + 6, boost)
                        elif u <= 0.75:
                            x = max(0, min(58, int(((u - 0.25) / 0.5) * 58)))
                            rgb = sample_rect_rgb(pixels, 64, 36, x, x + 6, y0, min(y1, y0 + 10), boost)
                        else:
                            y = max(y0, min(y1 - 6, int(y0 + ((u - 0.75) / 0.25) * max(1, ch - 6))))
                            rgb = sample_rect_rgb(pixels, 64, 36, 52, 64, y, y + 6, boost)
                else:
                    if bg_mode == 1:
                        rgb = (int(bg_rgb[0] * bg_scale), int(bg_rgb[1] * bg_scale), int(bg_rgb[2] * bg_scale))
                    elif bg_mode == 2:
                        right_tail = max(0, count - 1 - me)
                        if i < ms:
                            wall_u = (i / (ms - 1)) * 0.35 if ms > 1 else 0.0
                        else:
                            wall_u = 0.65 + ((i - me - 1) / (right_tail - 1)) * 0.35 if right_tail > 1 else 1.0
                        e = mix_rgb(c_l, c_r, wall_u)
                        rgb = (int(e[0] * bg_scale), int(e[1] * bg_scale), int(e[2] * bg_scale))
                    elif bg_mode == 3:
                        rgb = (0, 0, 0)
                    else:
                        rgb = (int(c_all[0] * bg_scale), int(c_all[1] * bg_scale), int(c_all[2] * bg_scale))

                for ch in range(3):
                    val = int(prev[i * 3 + ch] * alpha + rgb[ch] * (1.0 - alpha))
                    prev[i * 3 + ch] = val
                    out[i * 3 + ch] = max(0, min(255, val))

            send_ddp_frame(sock, esp_ip, out)
            elapsed = time.time() - t0
            if elapsed < frame_dt:
                time.sleep(frame_dt - elapsed)
    except KeyboardInterrupt:
        try:
            _DIRECT.open(f"http://{esp_host}/api/stream/stop", timeout=1.0).close()
        except Exception:
            pass
        print("\n[DDP] Stopped cleanly.")


def main():
    ap = argparse.ArgumentParser(description="Chaos Light Screen Ambilight Bridge & Localhost Studio")
    ap.add_argument("--ip", help="ESP32 IP or mDNS hostname (default: auto-discover 192.168.1.38 / chaos-light.local)")
    ap.add_argument("--port", type=int, default=8765, help="Localhost web studio port (default: 8765)")
    ap.add_argument("--desktop", action="store_true", help="Capture entire desktop natively via DDP UDP without a browser tab")
    ap.add_argument("--fps", type=int, default=30, help="Target FPS in --desktop mode (default: 30)")
    ap.add_argument("--no-open", action="store_true", help="Do not auto-open browser window")
    args = ap.parse_args()

    esp_host = discover_esp_ip(args.ip)
    print(f"[Chaos Light] Target device: http://{esp_host}/", flush=True)

    if args.desktop:
        run_desktop_ambilight(esp_host, args.fps)
        return

    class ThreadedHTTPServer(socketserver.ThreadingMixIn, http.server.HTTPServer):
        daemon_threads = True
        allow_reuse_address = True

    srv = ThreadedHTTPServer(("127.0.0.1", args.port), make_proxy_handler(esp_host))
    url = f"http://localhost:{args.port}/"
    print(f"[Ambilight Studio] Open {url} (Screen Share enabled natively!)", flush=True)
    if not args.no_open:
        try:
            webbrowser.open(url)
        except Exception:
            pass
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")


if __name__ == "__main__":
    main()
