#!/usr/bin/env python3
"""
LumiOS / Chaos ESP32 Light — Localhost Studio Server
Enables Chromium & Safari Secure Context (window.isSecureContext = true)
for real-time 60 FPS Cinema Ambilight Screen Capture & Audio Reactive Sync.

Usage:
    python3 local_server.py
    python3 local_server.py --port 8080 --ip 10.187.80.233
"""

import sys
import os
import argparse
import http.server
import socketserver
import urllib.request
import urllib.parse
import urllib.error

ESP32_DEFAULT_IP = "10.187.80.233"
DEFAULT_PORT = 8080

WORKSPACE_DIR = os.path.dirname(os.path.abspath(__file__))
DIST_DIR = os.path.join(WORKSPACE_DIR, "chaos-esp32-light", "dist")
SRC_DIR = os.path.join(WORKSPACE_DIR, "chaos-esp32-light")

PROXY_PREFIXES = (
    "/status",
    "/json",
    "/set",
    "/oled",
    "/media",
    "/art",
    "/lyrics",
    "/presets.json",
)

class SecureContextStudioHandler(http.server.SimpleHTTPRequestHandler):
    target_esp_ip = ESP32_DEFAULT_IP

    def __init__(self, *args, **kwargs):
        # Serve from dist/ if built, otherwise src
        base_dir = DIST_DIR if os.path.exists(os.path.join(DIST_DIR, "index.html")) else SRC_DIR
        super().__init__(*args, directory=base_dir, **kwargs)

    def end_headers(self):
        # Add CORS and security policy headers for local streaming
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS, PUT, DELETE")
        self.send_header("Access-Control-Allow-Headers", "*")
        self.send_header("Cache-Control", "no-cache, no-store, must-revalidate")
        super().end_headers()

    def do_OPTIONS(self):
        self.send_response(200)
        self.end_headers()

    def is_proxy_path(self, path):
        clean_path = path.split("?")[0]
        return any(clean_path == prefix or clean_path.startswith(prefix + "/") for prefix in PROXY_PREFIXES)

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        # Check if URL overrides ESP32 IP (?ip=x.x.x.x)
        query = urllib.parse.parse_qs(parsed.query)
        if "ip" in query:
            SecureContextStudioHandler.target_esp_ip = query["ip"][0]

        # Proxy ESP32 REST API requests directly to hardware
        if self.is_proxy_path(parsed.path):
            self.proxy_request("GET")
            return

        # Default static file serving (index.html, assets)
        super().do_GET()

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        if self.is_proxy_path(parsed.path):
            self.proxy_request("POST")
            return
        self.send_error(404, "Not Found")

    def proxy_request(self, method):
        target_url = f"http://{self.target_esp_ip}{self.path}"
        body = None
        content_type = self.headers.get("Content-Type", "application/json")

        if method == "POST":
            content_length = int(self.headers.get("Content-Length", 0))
            if content_length > 0:
                body = self.rfile.read(content_length)

        try:
            req = urllib.request.Request(
                target_url,
                data=body,
                headers={"Content-Type": content_type},
                method=method
            )
            with urllib.request.urlopen(req, timeout=3.0) as resp:
                data = resp.read()
                self.send_response(resp.status)
                self.send_header("Content-Type", resp.headers.get("Content-Type", "application/json"))
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
        except urllib.error.HTTPError as e:
            err_data = e.read()
            self.send_response(e.code)
            self.send_header("Content-Type", e.headers.get("Content-Type", "application/json"))
            self.send_header("Content-Length", str(len(err_data)))
            self.end_headers()
            self.wfile.write(err_data)
        except Exception as e:
            err_msg = f'{{"error":"Failed to connect to ESP32 at {self.target_esp_ip}: {str(e)}"}}'.encode("utf-8")
            self.send_response(502)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(err_msg)))
            self.end_headers()
            self.wfile.write(err_msg)

class ThreadingTCPServer(socketserver.ThreadingMixIn, socketserver.TCPServer):
    allow_reuse_address = True
    daemon_threads = True

def check_esp32(ip):
    try:
        with urllib.request.urlopen(f"http://ip/status" if not ip.startswith("http") else f"{ip}/status", timeout=1.0) as resp:
            return resp.status == 200
    except Exception:
        try:
            with urllib.request.urlopen(f"http://{ip}/status", timeout=1.0) as resp:
                return resp.status == 200
        except Exception:
            return False

def main():
    parser = argparse.ArgumentParser(description="LumiOS Localhost Secure Context Studio Server")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="Port to listen on (default: 8080)")
    parser.add_argument("--ip", type=str, default=ESP32_DEFAULT_IP, help="Target ESP32 IP address (default: 10.187.80.233)")
    parser.add_argument("--host", type=str, default="127.0.0.1", help="Host interface to bind (default: 127.0.0.1)")
    args = parser.parse_args()

    SecureContextStudioHandler.target_esp_ip = args.ip

    print("=" * 66)
    print("  🚀 LumiOS Studio — Localhost Secure Context Server")
    print("=" * 66)
    print(f"  • Localhost URL:   http://localhost:{args.port}/")
    print(f"  • Bound Interface: http://{args.host}:{args.port}/")
    print(f"  • Target ESP32:    http://{args.ip}/")
    print("  • Secure Context:  ENABLED (window.isSecureContext = true)")
    print("  • Screen Capture:  FULL UNRESTRICTED PERMISSION (getDisplayMedia)")
    print("  • Audio Sync:      FULL UNRESTRICTED PERMISSION (getUserMedia)")
    print("=" * 66)

    # Check ESP32 connectivity
    online = check_esp32(args.ip)
    if online:
        print(f"  [✓] ESP32 at {args.ip} is ONLINE & Responding!")
    else:
        print(f"  [!] Note: ESP32 at {args.ip} not detected yet (will connect dynamically)")

    print(f"\n  👉 Open in your browser: http://localhost:{args.port}/?ip={args.ip}\n")
    print("  Press Ctrl+C to stop server.\n")

    try:
        with ThreadingTCPServer((args.host, args.port), SecureContextStudioHandler) as httpd:
            httpd.serve_forever()
    except KeyboardInterrupt:
        print("\n[*] Server stopped.")

if __name__ == "__main__":
    main()
