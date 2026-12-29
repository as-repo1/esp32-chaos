with open("src/main.cpp", "r") as f:
    lines = f.readlines()

out = []
for line in lines:
    if "DisplayManager::begin();" in line or "DisplayManager::showBoot();" in line:
        continue
    if "StorageManager::begin();" in line:
        out.append("    DisplayManager::begin();\n    DisplayManager::showBoot();\n")
    out.append(line)

with open("src/main.cpp", "w") as f:
    f.writelines(out)
