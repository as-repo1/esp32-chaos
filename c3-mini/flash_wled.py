#!/usr/bin/env python3
import os
import subprocess
import sys
import time
import urllib.request
import json
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
SSID = sys.argv[2] if len(sys.argv) > 2 else "v20p"
PASS = sys.argv[3] if len(sys.argv) > 3 else "honululu"

DIR = os.path.dirname(os.path.abspath(__file__))
ESPTOOL = "/home/chaos/.local/share/pipx/venvs/esptool/bin/esptool"
if not os.path.exists(ESPTOOL):
    ESPTOOL = "esptool"

BOOTLOADER = os.path.join(DIR, "bootloader_c3_8m.bin")
PARTITIONS = os.path.join(DIR, "partitions_c3_4m.bin")
FIRMWARE   = os.path.join(DIR, "WLED_16.0.1_ESP32-C3.bin")


def flash_wled():
    cmd = [
        ESPTOOL,
        "-p", PORT,
        "-b", "460800",
        "--before", "default-reset",
        "--after", "hard-reset",
        "write-flash",
        "--flash-mode", "dio",
        "--flash-size", "4MB",
        "0x0", BOOTLOADER,
        "0x8000", PARTITIONS,
        "0x10000", FIRMWARE,
    ]
    print("Flashing WLED v16.0.1 to", PORT)
    subprocess.run(cmd, check=True)


def build_improv_wifi_packet(ssid: str, password: str) -> bytes:
    ssid_b = ssid.encode("utf-8")
    pwd_b = password.encode("utf-8")
    inner = bytes([len(ssid_b)]) + ssid_b + bytes([len(pwd_b)]) + pwd_b
    rpc = bytes([0x01, len(inner)]) + inner
    base = b"IMPROV" + bytes([0x01, 0x03, len(rpc)]) + rpc
    checksum = sum(base) & 0xFF
    return base + bytes([checksum])


def provision_wifi():
    print(f"Waiting for WLED to boot on {PORT}...")
    time.sleep(3.0)

    packet = build_improv_wifi_packet(SSID, PASS)
    s = serial.Serial(PORT, 115200, timeout=1)
    time.sleep(0.5)
    print(f"Sending Improv Wi-Fi credentials for SSID '{SSID}'...")
    s.write(packet)
    s.flush()

    url = None
    start = time.time()
    buf = b""
    while time.time() - start < 20:
        if s.in_waiting:
            chunk = s.read(s.in_waiting)
            buf += chunk
            idx = buf.find(b"http://")
            if idx != -1:
                # Extract URL up to checksum/newline
                tail = buf[idx:]
                end = len(tail)
                for i, b in enumerate(tail):
                    if b < 32 or b > 126:
                        end = i
                        break
                url = tail[:end].decode("ascii", errors="ignore")
                break
        time.sleep(0.25)

    s.close()
    if url:
        print(f"WLED connected to '{SSID}' -> {url}")
    else:
        print("Improv response timeout (Wi-Fi may already be saved from flash).")
    return url


if __name__ == "__main__":
    flash_wled()
    url = provision_wifi()
    if url:
        try:
            with urllib.request.urlopen(f"{url}/json/info", timeout=5) as resp:
                info = json.loads(resp.read().decode())
                print(f"Verified WLED {info.get('ver')} on {info.get('ip')} (signal {info.get('wifi', {}).get('signal')}%)")
        except Exception as e:
            print("HTTP check note:", e)
