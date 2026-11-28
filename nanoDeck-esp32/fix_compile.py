import sys

# Fix main.cpp
with open('src/main.cpp', 'r') as f:
    content = f.read()

# I added AppReader appReader; but maybe it was placed wrongly.
if 'AppReader     appReader;' not in content:
    content = content.replace('AppGPIO       appGPIO;', 'AppGPIO       appGPIO;\nAppReader     appReader;')
with open('src/main.cpp', 'w') as f:
    f.write(content)

# Fix apps_tools.cpp
with open('src/apps/apps_tools.cpp', 'r') as f:
    content = f.read()

# I messed up the injection. Let's just fix the whole AppQuotes block.
target_start = '// AppQuotes'
target_end = 'AppGPIO'

start_idx = content.find(target_start)
end_idx = content.find('// ══════════════════════════════════════════════════════════════════════════════', start_idx + 10)
end_idx = content.find('// ══════════════════════════════════════════════════════════════════════════════', end_idx + 10) # AppGPIO start

if start_idx != -1 and end_idx != -1:
    new_quotes = '''// AppQuotes
// ══════════════════════════════════════════════════════════════════════════════
#include <SPIFFS.h>

static String QUOTES_BANK[20];
static uint8_t QUOTE_COUNT = 0;
static bool quotesLoaded = false;

static void loadQuotes() {
    if (quotesLoaded) return;
    QUOTE_COUNT = 0;
    if (SPIFFS.exists("/quotes.json")) {
        fs::File f = SPIFFS.open("/quotes.json", "r");
        String current = "";
        while (f.available()) {
            char c = f.read();
            if (c == '\\n' && current.length() == 0) {
            } else if (c == '\\n' && f.peek() == '\\n') {
                if(QUOTE_COUNT < 20) QUOTES_BANK[QUOTE_COUNT++] = current;
                current = "";
                f.read(); 
            } else {
                current += c;
            }
        }
        if (current.length() > 0 && QUOTE_COUNT < 20) {
            QUOTES_BANK[QUOTE_COUNT++] = current;
        }
        f.close();
    }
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
    
    char line[32];
    int16_t y = cardY + 28;
    const char* p = q;
    while (*p) {
        const char* nl = strchr(p, '\\n');
        size_t len = nl ? nl - p : strlen(p);
        strlcpy(line, p, min(len + 1, (size_t)32u));
        int16_t textW = strlen(line) * 6;
        int16_t x = cardX + (cardW - textW) / 2;
        spr.drawString(line, max((int16_t)(cardX + 10), x), y);
        y += 14;
        if (!nl) break;
        p = nl + 1;
    }
    
    spr.setTextColor(T.accent);
    spr.setTextSize(2);
    spr.drawString("\\"", cardX + cardW - 18, y + 2);
    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("< auto (30s)  > next quote", 4, TFT_H - 10);
}

'''
    content = content[:start_idx] + new_quotes + content[end_idx:]
    with open('src/apps/apps_tools.cpp', 'w') as f:
        f.write(content)
