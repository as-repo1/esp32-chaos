import sys

with open('src/apps/apps_productivity.h', 'r') as f:
    content = f.h_content = f.read()

reader_h = '''
// ── AppReader (E-Reader / Notepad) ───────────────────────────────────────────
class AppReader : public AppBase {
    String _fileName;
    uint32_t _offset = 0;
    bool _loaded = false;
public:
    void onEnter() override;
    void onButtonLeft(bool isHold) override;
    void onButtonRight(bool isLong) override;
    void renderTFT(TFT_eSprite& spr) override;
    const char* getTitle() override { return "Reader"; }
    const char* getIconChar() override { return "R"; }
    const char* getCategory() override { return "Tools"; }
    const char* getDesc() override { return "Read Text Files"; }
    const char* getOledHint() override { return "< prev page  > next page"; }
};
'''

if 'AppReader' not in content:
    with open('src/apps/apps_productivity.h', 'w') as f:
        f.write(content + reader_h)


with open('src/apps/apps_productivity.cpp', 'r') as f:
    content = f.read()

reader_cpp = '''// ══════════════════════════════════════════════════════════════════════════════
// AppReader
// ══════════════════════════════════════════════════════════════════════════════
#include <SPIFFS.h>

void AppReader::onEnter() {
    _offset = 0;
    _loaded = false;
    _fileName = "/note.txt";
}

void AppReader::onButtonLeft(bool isHold) {
    if (isHold) _offset = 0;
    else if (_offset > 0) _offset--;
}

void AppReader::onButtonRight(bool isLong) {
    _offset++;
}

void AppReader::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Reader [Pg %d]", _offset + 1);
    DisplayManager::drawHeader(hdr);

    const int16_t cardX = 2, cardY = 18, cardW = TFT_W - 4, cardH = 126;
    spr.fillRect(cardX, cardY, cardW, cardH, T.surface);
    spr.drawRect(cardX, cardY, cardW, cardH, T.primary);
    
    spr.setTextSize(1);
    spr.setTextColor(T.text);
    
    if (!SPIFFS.exists(_fileName)) {
        spr.drawString("No note.txt found", cardX + 10, cardY + 20);
        spr.setTextColor(T.dim);
        spr.drawString("Upload via Web UI", cardX + 10, cardY + 40);
        return;
    }
    
    File f = SPIFFS.open(_fileName, "r");
    if (!f) {
        spr.drawString("Error opening file", cardX + 10, cardY + 20);
        return;
    }
    
    // We can fit about 11 lines of text, 20 chars per line (6x8 font, so 120 pixels wide -> 20 chars max)
    const uint8_t maxLines = 12;
    const uint8_t charsPerLine = 20;
    const uint16_t charsPerPage = maxLines * charsPerLine; // very rough
    
    // Advance to offset
    uint16_t linesToSkip = _offset * maxLines;
    uint16_t linesRead = 0;
    String currentLine = "";
    
    // Skip lines
    while (f.available() && linesRead < linesToSkip) {
        char c = f.read();
        if (c == '\\n' || currentLine.length() >= charsPerLine - 1) {
            linesRead++;
            currentLine = "";
        } else {
            currentLine += c;
        }
    }
    
    // If we skipped past EOF, revert offset
    if (!f.available() && linesRead < linesToSkip && _offset > 0) {
        _offset--;
        f.close();
        return; // will re-render next frame
    }
    
    // Read and print page
    uint8_t drawnLines = 0;
    currentLine = "";
    int16_t y = cardY + 4;
    
    while (f.available() && drawnLines < maxLines) {
        char c = f.read();
        if (c == '\\n' || currentLine.length() >= charsPerLine - 1) {
            if(c != '\\n' && c != '\\r') currentLine += c; // append last char if wrapping
            spr.drawString(currentLine, cardX + 4, y);
            y += 10;
            drawnLines++;
            currentLine = "";
        } else if (c != '\\r') {
            currentLine += c;
        }
    }
    
    if (currentLine.length() > 0 && drawnLines < maxLines) {
        spr.drawString(currentLine, cardX + 4, y);
    }
    
    f.close();
}
'''

if 'AppReader' not in content:
    with open('src/apps/apps_productivity.cpp', 'w') as f:
        f.write(content + reader_cpp)


with open('src/main.cpp', 'r') as f:
    content = f.read()

main_target = '    &appMedia, &appVisualizer, &appMacros, &appQuotes, &appGPIO\n};'
main_repl = '    &appMedia, &appVisualizer, &appMacros, &appQuotes, &appGPIO, &appReader\n};'

if '&appReader' not in content:
    content = content.replace(main_target, main_repl)
    content = content.replace('AppGPIO       appGPIO;', 'AppGPIO       appGPIO;\nAppReader     appReader;')
    with open('src/main.cpp', 'w') as f:
        f.write(content)

with open('src/apps/apps_system.cpp', 'r') as f:
    content = f.read()

names_target = '''static const char* ALL_APP_NAMES[14] = {
    "Clock", "Weather", "Graph", "Network", "System",
    "Settings", "Pomodoro", "Notepad", "Alarm",
    "Media", "Visualizer", "Macros", "Quotes", "GPIO Bus"
};'''

names_repl = '''static const char* ALL_APP_NAMES[15] = {
    "Clock", "Weather", "Graph", "Network", "System",
    "Settings", "Pomodoro", "Tasks", "Alarm",
    "Media", "Visualizer", "Macros", "Quotes", "GPIO", "Reader"
};'''

if 'ALL_APP_NAMES[14]' in content:
    content = content.replace(names_target, names_repl)
    
    # Also fix _appSel modulo logic
    content = content.replace('_appSel = (_appSel - 1 + 15) % 15;', '_appSel = (_appSel - 1 + 16) % 16;')
    content = content.replace('_appSel = (_appSel + 1) % 15;', '_appSel = (_appSel + 1) % 16;')
    content = content.replace('i < 14', 'i < 15')
    
    with open('src/apps/apps_system.cpp', 'w') as f:
        f.write(content)

print("Patched Apps")
