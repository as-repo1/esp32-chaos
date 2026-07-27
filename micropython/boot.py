# ==============================================================================
# 🚀 NOTHING OS WORKSTATION - MICROPYTHON BOOTLOADER MODULE
# ==============================================================================
import machine
import time
import gc
import network
import config

# 1. Enable Garbage Collection & Maximize CPU Performance (240 MHz)
gc.enable()
try:
    machine.freq(240000000)
    print(f"[SYSTEM] CPU Frequency set to: {machine.freq() / 1000000:.0f} MHz")
except Exception as e:
    print(f"[SYSTEM] Notice: Could not set 240MHz frequency: {e}")

# Global Network IP variable shared with displays & telemetry web server
network_ip = "STANDALONE"
network_mode = "AP"

def setup_wifi():
    global network_ip, network_mode
    print(f"\n[WIFI] Initializing WiFi network hardware...")
    
    # Try connecting to WiFi Station (Router)
    sta_if = network.WLAN(network.STA_IF)
    sta_if.active(True)
    sta_if.connect(config.DEFAULT_WIFI_SSID, config.DEFAULT_WIFI_PASS)
    
    start_time = time.time()
    print(f"[WIFI] Connecting to SSID: '{config.DEFAULT_WIFI_SSID}'", end="")
    while not sta_if.isconnected() and (time.time() - start_time) < config.WIFI_CONNECT_TIMEOUT_SEC:
        print(".", end="")
        time.sleep(0.5)
    print("")
    
    if sta_if.isconnected():
        if_config = sta_if.ifconfig()
        network_ip = if_config[0]
        network_mode = "STA"
        print(f"[WIFI] Successfully connected to Wi-Fi Station!")
        print(f"[WIFI] Active IP Address: {network_ip} (Subnet: {if_config[1]})")
        print(f"[WIFI] Open http://{network_ip} in your web browser to access the companion dashboard.")
    else:
        # Graceful fallback to Access Point (AP) mode if Station connection fails
        print(f"[WIFI] Station connection timed out. Falling back to Access Point Mode...")
        sta_if.active(False)
        ap_if = network.WLAN(network.AP_IF)
        ap_if.active(True)
        try:
            ap_if.config(essid=config.AP_SSID, password=config.AP_PASS, authmode=3) # WPA2-PSK
        except Exception:
            ap_if.config(essid=config.AP_SSID) # fallback for basic config
        
        time.sleep(1)
        if_config = ap_if.ifconfig()
        network_ip = if_config[0] # Typically 192.168.4.1
        network_mode = "AP"
        print(f"[WIFI] Access Point broadcast active!")
        print(f"[WIFI] SSID: {config.AP_SSID} | Pass: {config.AP_PASS}")
        print(f"[WIFI] Connect your computer or smartphone to this Wi-Fi network and visit http://{network_ip}")

# Execute WiFi Boot Routine
setup_wifi()
gc.collect()
print(f"[SYSTEM] Bootloader sequence finalized. Free RAM: {gc.mem_free() / 1024:.1f} KB\n")
