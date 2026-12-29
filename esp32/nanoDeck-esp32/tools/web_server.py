#!/usr/bin/env python3
"""
NanoDeck Web Dashboard Server
=============================
Standalone lightweight web server providing the NanoDeck Web Dashboard UI and
high-speed REST/WebSocket bridge to your ESP32 device.

Usage:
  python3 tools/web_server.py [--port 8080] [--host 0.0.0.0] [--esp 192.168.1.15]
"""

import os
import sys
import json
import time
import socket
import urllib.request
import urllib.parse
import urllib.error
from http.server import HTTPServer, BaseHTTPRequestHandler

DEFAULT_PORT = 8080
DEFAULT_HOST = "0.0.0.0"
DEFAULT_ESP_IP = "192.168.1.15"

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WWW_DIR = os.path.join(BASE_DIR, "data", "www")
INDEX_HTML = os.path.join(WWW_DIR, "index.html")

ESP_TARGET_IP = DEFAULT_ESP_IP


def get_local_ips():
    """Discover all local IP addresses for easy connection."""
    ips = []
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ips.append(s.getsockname()[0])
        s.close()
    except Exception:
        pass
    if "127.0.0.1" not in ips:
        ips.append("127.0.0.1")
    return ips


def esp_request(method, path, body=None, headers=None, timeout=2.5):
    """Forward a request to the ESP32 device."""
    global ESP_TARGET_IP
    url = f"http://{ESP_TARGET_IP}{path}"
    req_headers = {"User-Agent": "NanoDeck-WebServer/2.0"}
    if headers:
        for k, v in headers.items():
            if k.lower() not in ("host", "content-length"):
                req_headers[k] = v

    data = body if isinstance(body, bytes) else (body.encode("utf-8") if body else None)
    req = urllib.request.Request(url, data=data, headers=req_headers, method=method)

    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            content_type = resp.headers.get("Content-Type", "application/json")
            return resp.status, content_type, resp.read()
    except urllib.error.HTTPError as e:
        return e.code, e.headers.get("Content-Type", "application/json"), e.read()
    except Exception as e:
        err_msg = json.dumps({"error": "ESP32 unreachable", "details": str(e), "espIP": ESP_TARGET_IP}).encode("utf-8")
        return 503, "application/json", err_msg


class NanoDeckWebHandler(BaseHTTPRequestHandler):
    def _send_response(self, code, content_type, data):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type, X-ESP-IP")
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        self.wfile.write(data)

    def do_OPTIONS(self):
        self._send_response(200, "text/plain", b"")

    def do_GET(self):
        global ESP_TARGET_IP
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path.rstrip("/")
        if not path:
            path = "/"

        # Dynamic target IP switch via query param: /api/target?ip=192.168.1.15
        if path == "/api/target":
            query = urllib.parse.parse_qs(parsed.query)
            if "ip" in query and query["ip"][0]:
                ESP_TARGET_IP = query["ip"][0].strip()
            data = json.dumps({"espIP": ESP_TARGET_IP, "status": "ok"}).encode("utf-8")
            self._send_response(200, "application/json", data)
            return

        # Server status info
        if path == "/api/status":
            info = {
                "server": "NanoDeck Web Server",
                "version": "2.0.0",
                "espIP": ESP_TARGET_IP,
                "localIPs": get_local_ips(),
                "time": int(time.time()),
            }
            self._send_response(200, "application/json", json.dumps(info).encode("utf-8"))
            return

        # Forward ESP32 API calls
        if path.startswith("/api/"):
            code, ctype, body = esp_request("GET", parsed.path + ("?" + parsed.query if parsed.query else ""))
            self._send_response(code, ctype, body)
            return

        # Serve static Web Dashboard UI (index.html)
        if path in ("/", "/index.html"):
            if os.path.exists(INDEX_HTML):
                with open(INDEX_HTML, "rb") as f:
                    content = f.read()
                self._send_response(200, "text/html; charset=utf-8", content)
                return
            else:
                self._send_response(404, "text/plain", b"index.html not found in data/www/")
                return

        # Check other static assets in data/www
        asset_path = os.path.normpath(os.path.join(WWW_DIR, path.lstrip("/")))
        if asset_path.startswith(WWW_DIR) and os.path.isfile(asset_path):
            ctype = "text/plain"
            if asset_path.endswith(".html"): ctype = "text/html"
            elif asset_path.endswith(".css"): ctype = "text/css"
            elif asset_path.endswith(".js"): ctype = "application/javascript"
            elif asset_path.endswith(".json"): ctype = "application/json"
            elif asset_path.endswith(".svg"): ctype = "image/svg+xml"
            elif asset_path.endswith(".png"): ctype = "image/png"
            with open(asset_path, "rb") as f:
                self._send_response(200, ctype, f.read())
            return

        self._send_response(404, "application/json", b'{"error":"Not Found"}')

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        path = parsed.path.rstrip("/")

        content_length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(content_length) if content_length > 0 else b""

        # Pass target header override if provided by client
        target_override = self.headers.get("X-ESP-IP")
        if target_override:
            global ESP_TARGET_IP
            ESP_TARGET_IP = target_override.strip()

        if path.startswith("/api/"):
            # Forward headers like Content-Type
            fwd_headers = {}
            if "Content-Type" in self.headers:
                fwd_headers["Content-Type"] = self.headers["Content-Type"]

            code, ctype, resp_data = esp_request("POST", parsed.path, body=body, headers=fwd_headers, timeout=10.0 if "ota" in path else 3.0)
            self._send_response(code, ctype, resp_data)
            return

        self._send_response(404, "application/json", b'{"error":"Not Found"}')

    def log_message(self, format, *args):
        # Print clean timestamped logs
        print(f"[{time.strftime('%H:%M:%S')}] {self.address_string()} - {format % args}")


def main():
    global ESP_TARGET_IP
    host = DEFAULT_HOST
    port = DEFAULT_PORT

    args = sys.argv[1:]
    i = 0
    while i < len(args):
        if args[i] == "--port" and i + 1 < len(args):
            port = int(args[i + 1])
            i += 2
        elif args[i] == "--host" and i + 1 < len(args):
            host = args[i + 1]
            i += 2
        elif args[i] == "--esp" and i + 1 < len(args):
            ESP_TARGET_IP = args[i + 1]
            i += 2
        elif args[i].isdigit():
            port = int(args[i])
            i += 1
    HTTPServer.allow_reuse_address = True
    server = HTTPServer((host, port), NanoDeckWebHandler)
    local_ips = get_local_ips()

    print("=" * 64)
    print(" 🚀 NanoDeck Web Dashboard Server Active")
    print("=" * 64)
    print(f"  • ESP32 Target Device : http://{ESP_TARGET_IP}")
    print(f"  • Serving Web App from: {INDEX_HTML}")
    print("  • Access URLs:")
    print(f"      Local Browser     : http://localhost:{port}")
    for ip in local_ips:
        print(f"      Network Device    : http://{ip}:{port}")
    print("=" * 64)
    print("Press Ctrl+C to stop.\n")

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[NanoDeck] Server shutting down cleanly.")


if __name__ == "__main__":
    main()
