#!/usr/bin/env python3
"""
LumiOS Media & Album Art Sync Utility
Streams active MPRIS metadata (Spotify, Chrome/Brave YouTube, VLC)
and 64x64 1-bit dithered Album Artwork to the ESP32-S3 OLED Music Player HUD.
"""

import os
import subprocess
import time
import urllib.parse
import urllib.request
import io
import json
from PIL import Image

if "DBUS_SESSION_BUS_ADDRESS" not in os.environ:
    uid_bus = f"/run/user/{os.getuid()}/bus"
    if os.path.exists(uid_bus):
        os.environ["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={uid_bus}"
    elif os.path.exists("/run/user/1000/bus"):
        os.environ["DBUS_SESSION_BUS_ADDRESS"] = "unix:path=/run/user/1000/bus"

ESP32_IP = "10.187.80.233"

def find_esp32_ip():
    global ESP32_IP
    # 1. Try cached IP
    try:
        with urllib.request.urlopen(f"http://{ESP32_IP}/status", timeout=0.6) as resp:
            if resp.status == 200:
                return ESP32_IP
    except Exception:
        pass

    # 2. Try mDNS
    try:
        with urllib.request.urlopen("http://esp32-light.local/status", timeout=0.8) as resp:
            if resp.status == 200:
                ESP32_IP = "esp32-light.local"
                return ESP32_IP
    except Exception:
        pass

    # 3. Check known IPs
    for test_ip in ("10.187.80.233", "10.142.252.233", "192.168.4.1"):
        try:
            with urllib.request.urlopen(f"http://{test_ip}/status", timeout=0.6) as resp:
                if resp.status == 200:
                    ESP32_IP = test_ip
                    return ESP32_IP
        except Exception:
            pass

    # 4. Scan local iPhone hotspot subnet (172.20.10.1 - 172.20.10.14)
    for i in range(1, 15):
        test_ip = f"172.20.10.{i}"
        try:
            with urllib.request.urlopen(f"http://{test_ip}/status", timeout=0.25) as resp:
                if resp.status == 200:
                    ESP32_IP = test_ip
                    print(f"[*] Discovered ESP32 at {test_ip}", flush=True)
                    return ESP32_IP
        except Exception:
            pass

    return ESP32_IP

def get_active_media():
    try:
        # Query playerctl format: status|player|title|artist|position_us|length_us|artUrl
        cmd = [
            "playerctl", "metadata", 
            "--format", "{{status}}|{{playerName}}|{{title}}|{{artist}}|{{position}}|{{mpris:length}}|{{mpris:artUrl}}"
        ]
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=1)
        if res.returncode == 0 and res.stdout.strip():
            parts = res.stdout.strip().split("|")
            if len(parts) >= 6:
                status = parts[0]
                player = parts[1]
                title = parts[2]
                artist = parts[3]
                art_url = parts[6] if len(parts) >= 7 else ""
                
                pos_sec = 0
                dur_sec = 0
                try:
                    pos_sec = int(int(parts[4]) / 1000000)
                except:
                    pass
                try:
                    dur_sec = int(int(parts[5]) / 1000000)
                except:
                    pass

                # Clean player name
                player_clean = player.lower()
                if "spot" in player_clean:
                    app = "spotify"
                elif "chrom" in player_clean or "brav" in player_clean or "edge" in player_clean or "you" in title.lower():
                    app = "youtube"
                else:
                    app = "music"

                return {
                    "app": app,
                    "title": title[:35] if title else "Unknown",
                    "artist": artist[:30] if artist else "Unknown Artist",
                    "pos": pos_sec,
                    "dur": dur_sec,
                    "status": status.lower(),
                    "art_url": art_url.strip()
                }
    except Exception:
        pass
    return None

def fetch_online_art(title, artist=""):
    """Fetches official high-res 600x600 album artwork via Apple/iTunes API"""
    if not title or title == "Waiting for Media...":
        return None
    try:
        query = urllib.parse.quote(f"{title} {artist}".strip())
        url = f"https://itunes.apple.com/search?term={query}&entity=song&limit=1"
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=3.5) as resp:
            data = json.loads(resp.read().decode())
            if data.get("results"):
                item = data["results"][0]
                art_url = item.get("artworkUrl100", "")
                if art_url:
                    return art_url.replace("100x100bb", "600x600bb")
    except Exception:
        pass
    return None

def get_android_media():
    """Queries USB/ADB connected Android phone for active playing media session"""
    try:
        res = subprocess.run(["adb", "shell", "dumpsys", "media_session"], capture_output=True, text=True, timeout=1.5)
        if res.returncode == 0 and res.stdout:
            txt = res.stdout
            for line in txt.splitlines():
                line = line.strip()
                if "description=" in line and "null" not in line:
                    val = line.split("description=", 1)[1]
                    parts = [p.strip() for p in val.split(",") if p.strip()]
                    if parts:
                        title = parts[0]
                        artist = parts[1] if len(parts) > 1 else "Phone Audio"
                        app = "spotify" if "spotify" in txt.lower() else "music"
                        is_playing = ("state=STATE_PLAYING" in txt or "state=3" in txt)
                        art = fetch_online_art(title, artist) or ""
                        return {
                            "app": app,
                            "title": title[:35],
                            "artist": artist[:30],
                            "pos": 0,
                            "dur": 240,
                            "status": "playing" if is_playing else "paused",
                            "art_url": art
                        }
    except Exception:
        pass
    return None

def convert_art_to_hex(art_url):
    """Downloads/loads art, crops to square, scales to 64x64, dithers to 1-bit XBM, returns 1024-char hex"""
    if not art_url:
        return None
    try:
        im = None
        if art_url.startswith("file://"):
            local_path = urllib.parse.unquote(art_url[7:])
            if os.path.exists(local_path):
                im = Image.open(local_path)
        elif art_url.startswith("http://") or art_url.startswith("https://"):
            req = urllib.request.Request(art_url, headers={"User-Agent": "Mozilla/5.0"})
            with urllib.request.urlopen(req, timeout=3) as resp:
                data = resp.read()
                im = Image.open(io.BytesIO(data))
        
        if im:
            w, h = im.size
            min_dim = min(w, h)
            left = (w - min_dim) // 2
            top = (h - min_dim) // 2
            im_sq = im.crop((left, top, left + min_dim, top + min_dim))
            im_64 = im_sq.resize((64, 64), Image.Resampling.LANCZOS).convert('L').convert('1')
            
            data = []
            for y in range(64):
                for bx in range(8):
                    byte_val = 0
                    for bit in range(8):
                        px = bx * 8 + bit
                        if px < 64:
                            p = im_64.getpixel((px, y))
                            if p:
                                byte_val |= (1 << bit)
                    data.append(byte_val)
            
            if len(data) == 512:
                return bytes(data).hex()
    except Exception:
        pass
    return None

def send_art_to_esp32(hex_data):
    try:
        ip = find_esp32_ip()
        url = f"http://{ip}/art"
        req = urllib.request.Request(url, data=hex_data.encode("ascii"), headers={"Content-Type": "text/plain"}, method="POST")
        with urllib.request.urlopen(req, timeout=2) as resp:
            pass
        return True
    except Exception:
        return False

def send_media_to_esp32(info):
    try:
        ip = find_esp32_ip()
        params = urllib.parse.urlencode({
            "app": info["app"],
            "title": info["title"],
            "artist": info["artist"],
            "pos": info["pos"],
            "dur": info["dur"],
            "status": info["status"]
        })
        url = f"http://{ip}/media?{params}"
        req = urllib.request.Request(url)
        with urllib.request.urlopen(req, timeout=1) as resp:
            pass
        return True
    except Exception:
        return False

def main():
    print(f"[*] Starting LumiOS Media & Album Art Sync -> http://{ESP32_IP}...", flush=True)
    print("[*] Streaming active Spotify / YouTube / Browser media with 64x64 Maximized Album Art!", flush=True)
    last_sent_meta = ""
    last_sent_art = ""
    
    while True:
        info = get_active_media() or get_android_media()
        if info:
            if not info.get("art_url"):
                info["art_url"] = fetch_online_art(info["title"], info["artist"])

            # 1. Check if album artwork needs to be uploaded (on track change)
            art_key = f"{info['title']}-{info['art_url']}"
            if art_key != last_sent_art:
                last_sent_art = art_key
                hex_art = convert_art_to_hex(info["art_url"])
                if hex_art:
                    ok_art = send_art_to_esp32(hex_art)
                    if ok_art:
                        print(f"[ART] Uploaded 64x64 Maximized Album Art for: {info['title']}", flush=True)

            # 2. Update track position & status
            meta_key = f"{info['title']}-{info['status']}-{info['pos']}"
            if meta_key != last_sent_meta:
                last_sent_meta = meta_key
                ok = send_media_to_esp32(info)
                state_icon = "▶" if info['status'] == "playing" else "⏸"
                print(f"[{state_icon}] ({info['app'].upper()}) {info['title']} - {info['artist']} [{info['pos']}s / {info['dur']}s]", flush=True)
        else:
            if last_sent_meta != "IDLE":
                last_sent_meta = "IDLE"
                send_media_to_esp32({
                    "app": "music",
                    "title": "Waiting for Media...",
                    "artist": "LumiOS Ready",
                    "pos": 0,
                    "dur": 0,
                    "status": "paused"
                })
                print("[*] Media player stopped/idle -> returning to Modern Watch Face", flush=True)
        
        time.sleep(1)

if __name__ == "__main__":
    main()
