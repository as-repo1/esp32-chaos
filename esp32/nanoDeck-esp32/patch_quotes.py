import sys

with open('src/apps/apps_tools.cpp', 'r') as f:
    lines = f.readlines()

new_lines = []
skip = False
for i, line in enumerate(lines):
    if i == 632:
        new_lines.append('''// AppQuotes
// ══════════════════════════════════════════════════════════════════════════════
#include <SPIFFS.h>

static String QUOTES_BANK[20];
static uint8_t QUOTE_COUNT = 0;
static bool quotesLoaded = false;

static void loadQuotes() {
    if (quotesLoaded) return;
    QUOTE_COUNT = 0;
    if (SPIFFS.exists("/quotes.json")) {
        File f = SPIFFS.open("/quotes.json", "r");
        String current = "";
        while (f.available()) {
            char c = f.read();
            if (c == '\\n' && current.length() == 0) {
                // blank line
            } else if (c == '\\n' && f.peek() == '\\n') {
                if(QUOTE_COUNT < 20) QUOTES_BANK[QUOTE_COUNT++] = current;
                current = "";
                f.read(); // skip next newline
            } else {
                current += c;
            }
        }
        if (current.length() > 0 && QUOTE_COUNT < 20) {
            QUOTES_BANK[QUOTE_COUNT++] = current;
        }
        f.close();
    }
    
    // Fallback if empty
    if (QUOTE_COUNT == 0) {
        QUOTES_BANK[0] = "Focus on\\nprogress,\\nnot perfection.";
        QUOTES_BANK[1] = "Done is better\\nthan perfect.";
        QUOTE_COUNT = 2;
    }
    quotesLoaded = true;
}

void AppQuotes::onEnter() { 
    _lastCycle = millis(); 
    quotesLoaded = false;
    loadQuotes();
}

void AppQuotes::onButtonRight(bool isLong) {
    if(QUOTE_COUNT > 0) _idx = (_idx + 1) % QUOTE_COUNT;
    _lastCycle = millis();
}

void AppQuotes::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (!quotesLoaded) loadQuotes();

    if (QUOTE_COUNT > 0 && millis() - _lastCycle > 30000) {
        _idx = (_idx + 1) % QUOTE_COUNT;
        _lastCycle = millis();
    }

    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Quotes [%d/%d]", QUOTE_COUNT > 0 ? _idx + 1 : 0, QUOTE_COUNT);
    DisplayManager::drawHeader(hdr);

    const int16_t cardX = 4, cardY = 20, cardW = TFT_W - 8, cardH = 124;
    spr.fillRect(cardX, cardY, cardW, cardH, T.surface);
    spr.drawRect(cardX, cardY, cardW, cardH, T.primary);
    spr.drawRect(cardX + 1, cardY + 1, cardW - 2, cardH - 2, T.dim);

    spr.setTextColor(T.accent);
    spr.setTextSize(2);
    spr.drawString("\\"", cardX + 8, cardY + 8);

    spr.setTextSize(1);
    spr.setTextColor(T.text);

    const char* q = QUOTE_COUNT > 0 ? QUOTES_BANK[_idx].c_str() : "No quotes.";
''')
        skip = True
    elif i == 682:
        skip = False
    elif not skip:
        new_lines.append(line)

with open('src/apps/apps_tools.cpp', 'w') as f:
    f.writelines(new_lines)
