import sys

with open('src/apps/apps_system.h', 'r') as f:
    content = f.read()

target = '''class AppNetwork : public AppBase {
public:
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Network"; }
    const char* getIconChar() override { return "N"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "WiFi Signal & Server IP"; }
    const char* getOledHint() override { return "> toggle server"; }
};'''

replacement = '''class AppNetwork : public AppBase {
    uint8_t _page = 0;
public:
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Network"; }
    const char* getIconChar() override { return "N"; }
    const char* getCategory() override { return "System"; }
    const char* getDesc() override { return "WiFi, Web UI & GitHub"; }
    const char* getOledHint() override { return "< prev page  > next page"; }
};'''

if target in content:
    with open('src/apps/apps_system.h', 'w') as f:
        f.write(content.replace(target, replacement))
    print("Patched apps_system.h")
else:
    print("Target not found.")
