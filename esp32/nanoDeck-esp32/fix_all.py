import sys

# 1. Fix network_manager.cpp INDEX_HTML_GZ_LEN -> INDEX_HTML_GZ_len
with open('src/net/network_manager.cpp', 'r') as f:
    content = f.read()
content = content.replace('INDEX_HTML_GZ_LEN', 'INDEX_HTML_GZ_len')
with open('src/net/network_manager.cpp', 'w') as f:
    f.write(content)

# 2. Fix apps_productivity.cpp File -> fs::File
with open('src/apps/apps_productivity.cpp', 'r') as f:
    content = f.read()
content = content.replace('File f = SPIFFS.open', 'fs::File f = SPIFFS.open')
with open('src/apps/apps_productivity.cpp', 'w') as f:
    f.write(content)

# 3. Fix apps_tools.cpp File -> fs::File
with open('src/apps/apps_tools.cpp', 'r') as f:
    content = f.read()
content = content.replace('File f = SPIFFS.open', 'fs::File f = SPIFFS.open')

# 3.1 Fix apps_tools.cpp missing quote rendering
missing_render = '''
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
}
'''
if 'const char* q = QUOTE_COUNT > 0 ? QUOTES_BANK[_idx].c_str() : "No quotes.";' in content:
    content = content.replace(
        'const char* q = QUOTE_COUNT > 0 ? QUOTES_BANK[_idx].c_str() : "No quotes.";',
        'const char* q = QUOTE_COUNT > 0 ? QUOTES_BANK[_idx].c_str() : "No quotes.";' + missing_render
    )
with open('src/apps/apps_tools.cpp', 'w') as f:
    f.write(content)

# 4. Fix main.cpp missing AppReader instantiation
with open('src/main.cpp', 'r') as f:
    content = f.read()
if 'AppReader     appReader;' not in content:
    content = content.replace('AppGPIO       appGPIO;', 'AppGPIO       appGPIO;\\nAppReader     appReader;')
with open('src/main.cpp', 'w') as f:
    f.write(content)
