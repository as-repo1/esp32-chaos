import sys

with open('platformio.ini', 'r') as f:
    content = f.read()

target = '''    h2zero/NimBLE-Arduino @ ^1.4.1
    t-vk/ESP32 BLE Keyboard @ ^0.3.2'''

replacement = '''    h2zero/NimBLE-Arduino @ ^1.4.1
    t-vk/ESP32 BLE Keyboard @ ^0.3.2
    ricmoo/QRCode @ ^0.0.1'''

if target in content:
    with open('platformio.ini', 'w') as f:
        f.write(content.replace(target, replacement))
    print("Patched platformio.ini")
else:
    print("Target not found.")
