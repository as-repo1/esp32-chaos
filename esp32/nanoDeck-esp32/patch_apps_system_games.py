import re

with open("src/apps/apps_system.cpp", "r") as f:
    content = f.read()

# Replace ALL_APP_NAMES robustly
content = re.sub(r'static const char\* ALL_APP_NAMES\[\d+\] = \{[^}]+\};', 
'''static const char* ALL_APP_NAMES[17] = {
    "Clock", "Weather", "Graph", "Network", "System",
    "Settings", "Pomodoro", "Tasks", "Alarm",
    "Media", "Visualizer", "Macros", "Quotes", "GPIO", "Reader",
    "Desk Pet", "Dino Run"
};''', content, flags=re.MULTILINE)

# Replace Modulos
content = re.sub(r'_appSel = \(_appSel - 1 \+ 16\) % 16;', r'_appSel = (_appSel - 1 + 18) % 18;', content)
content = re.sub(r'_appSel = \(_appSel \+ 1\) % 16;', r'_appSel = (_appSel + 1) % 18;', content)

# Replace if (_appSel == 14 || isLong)
content = re.sub(r'if \(_appSel == 14 \|\| isLong\)', r'if (_appSel == 17 || isLong)', content)
# Replace if (i < 15)
content = re.sub(r'if \(i < 15\)', r'if (i < 17)', content)
# Replace if (i == 15)
content = re.sub(r'if \(i == 15\) \{', r'if (i == 17) {', content)
# Update Item 14: Back / Save comment just in case
content = re.sub(r'Item 14: Back / Save', r'Item 17: Back / Save', content)

with open("src/apps/apps_system.cpp", "w") as f:
    f.write(content)
