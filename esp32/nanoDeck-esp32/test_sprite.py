import sys
with open("src/display/display_manager.cpp", "r") as f:
    content = f.read()

if "createSprite" in content and "Failed to create sprite" not in content:
    content = content.replace("_spr.createSprite(TFT_W, TFT_H);", 
        "void* p = _spr.createSprite(TFT_W, TFT_H);\\n    if (!p) Serial.println(\"Failed to create sprite!\"); else Serial.println(\"Sprite created successfully.\");")
    with open("src/display/display_manager.cpp", "w") as f:
        f.write(content)
