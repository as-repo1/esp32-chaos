#!/usr/bin/env python3
"""
Chaos Light — 1-Command Wireless OTA Firmware Push (No USB Cable Needed)

Compiles c3_light_studio with dual-OTA partition scheme (min_spiffs) and uploads
the compiled .bin directly over Wi-Fi via HTTP POST /api/update.

Usage:
  python3 tools/ota_push.py
  python3 tools/ota_push.py --ip 192.168.1.38
  python3 tools/ota_push.py --bin path/to/firmware.bin --ip chaos-light.local
"""

import argparse
import json
import os
import subprocess
import sys
import tempfile
import urllib.request
import uuid

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
SKETCH_DIR = os.path.dirname(SCRIPT_DIR)
DEFAULT_FQBN = "esp32:esp32:esp32:PartitionScheme=min_spiffs"
_DIRECT = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def find_device(explicit_ip):
    for host in ([explicit_ip] if explicit_ip else []) + ["chaos-light.local", "192.168.1.38", "192.168.4.1"]:
        if not host:
            continue
        try:
            with _DIRECT.open(f"http://{host}/api/status", timeout=1.5) as r:
                if r.status == 200:
                    return host
        except Exception:
            pass
    return explicit_ip or "chaos-light.local"


def compile_sketch(fqbn, out_dir):
    print(f"[Build] Compiling {SKETCH_DIR} ({fqbn})...", flush=True)
    subprocess.check_call(
        ["arduino-cli", "compile", "--fqbn", fqbn, "--output-dir", out_dir, SKETCH_DIR]
    )
    bin_path = os.path.join(out_dir, "c3_light_studio.ino.bin")
    if not os.path.exists(bin_path):
        bins = [f for f in os.listdir(out_dir) if f.endswith(".ino.bin")]
        if not bins:
            raise FileNotFoundError("Compiled .ino.bin not found")
        bin_path = os.path.join(out_dir, bins[0])
    return bin_path


def upload_http_ota(host, bin_path):
    data = open(bin_path, "rb").read()
    size = len(data)
    boundary = "----ChaosOTA" + uuid.uuid4().hex
    head = (
        f"--{boundary}\r\n"
        f'Content-Disposition: form-data; name="firmware"; filename="{os.path.basename(bin_path)}"\r\n'
        f"Content-Type: application/octet-stream\r\n\r\n"
    ).encode("utf-8")
    tail = f"\r\n--{boundary}--\r\n".encode("utf-8")
    payload = head + data + tail

    url = f"http://{host}/api/update?size={size}"
    print(f"[OTA] Pushing {size // 1024} KB wirelessly -> http://{host}/api/update ...", flush=True)
    req = urllib.request.Request(
        url,
        data=payload,
        headers={
            "Content-Type": f"multipart/form-data; boundary={boundary}",
            "Content-Length": str(len(payload)),
        },
        method="POST",
    )
    with _DIRECT.open(req, timeout=90) as resp:
        res = json.loads(resp.read().decode("utf-8", errors="replace"))
        if resp.status == 200 and res.get("ok"):
            print("[OTA] Success! Device verified flash and is rebooting.", flush=True)
            return
        raise RuntimeError(f"OTA rejected: {res}")


def main():
    ap = argparse.ArgumentParser(description="Compile & push Chaos Light firmware over Wi-Fi (no USB)")
    ap.add_argument("--ip", help="Device IP or hostname (default: auto-discover chaos-light.local / 192.168.1.38)")
    ap.add_argument("--fqbn", default=DEFAULT_FQBN, help=f"Target FQBN (default: {DEFAULT_FQBN})")
    ap.add_argument("--bin", help="Upload pre-built .bin file instead of compiling")
    args = ap.parse_args()

    host = find_device(args.ip)
    print(f"[Target] http://{host}/", flush=True)

    if args.bin:
        upload_http_ota(host, args.bin)
        return

    with tempfile.TemporaryDirectory() as tmp:
        bin_path = compile_sketch(args.fqbn, tmp)
        upload_http_ota(host, bin_path)


if __name__ == "__main__":
    main()
