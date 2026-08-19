#include "apps_tools.h"
#include "../display/display_manager.h"
#include "../net/network_manager.h"

// ══════════════════════════════════════════════════════════════════════════════
// AppDocker
// ══════════════════════════════════════════════════════════════════════════════
void AppDocker::onButtonLeft(bool isHold) {
    if (g_dockerCount == 0) return;
    if (isHold) _sel = (_sel - 1 + g_dockerCount) % g_dockerCount;
    else        _sel = (_sel + 1) % g_dockerCount;
}

void AppDocker::onButtonRight(bool isLong) {
    if (g_dockerCount == 0 || _sel >= g_dockerCount) return;
    char ep[128];
    snprintf(ep, sizeof(ep), "http://%s:%d/api/docker/%s/restart",
             g_cfg.serverIP, g_cfg.serverPort, g_docker[_sel].name);
    DisplayManager::showToast("Restarting container...");
    NetworkManager::postAsync(ep);
}

void AppDocker::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Docker Containers");

    if (g_dockerCount == 0) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("No containers found", 6, 60);
        return;
    }

    for (uint8_t i = 0; i < g_dockerCount && i < 5; i++) {
        int16_t y = 24 + i * 24;
        bool sel = (i == (uint8_t)_sel);
        spr.fillRoundRect(3, y, TFT_W - 6, 22, 3, sel ? T.primary : T.surface);

        bool running = (strncmp(g_docker[i].status, "running", 7) == 0);
        uint16_t dotCol = running ? T.secondary : T.accent;
        spr.fillCircle(12, y + 11, 4, dotCol);

        spr.setTextSize(1);
        spr.setTextColor(sel ? T.bg : T.text);
        char name[20]; strlcpy(name, g_docker[i].name, sizeof(name));
        spr.drawString(name, 22, y + 6);

        spr.setTextColor(sel ? T.bg : dotCol);
        spr.drawString(g_docker[i].status, TFT_W - strlen(g_docker[i].status) * 6 - 8, y + 6);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// AppMedia
// ══════════════════════════════════════════════════════════════════════════════
static void postMediaAction(const char* action) {
    char ep[128];
    snprintf(ep, sizeof(ep), "http://%s:%d/api/media/%s", g_cfg.serverIP, g_cfg.serverPort, action);
    NetworkManager::postAsync(ep);
}

void AppMedia::onButtonLeft(bool isHold) { postMediaAction(isHold ? "prev" : "next"); }
void AppMedia::onButtonRight(bool isLong) { postMediaAction(isLong ? "stop" : "toggle"); }

void AppMedia::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Media Player");

    if (!g_media.available) {
        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("No Media Active", 12, 60);
        return;
    }

    // Album Art / Graphic Placeholder
    uint16_t artCol = g_media.playing ? T.primary : T.dim;
    spr.fillRoundRect(8, 26, 44, 44, 4, artCol);
    spr.fillRoundRect(12, 30, 36, 36, 3, T.surface);

    if (g_media.playing) {
        spr.fillTriangle(24, 38, 24, 58, 40, 48, T.primary);
    } else {
        spr.fillRect(23, 38, 6, 20, T.dim);
        spr.fillRect(33, 38, 6, 20, T.dim);
    }

    // Track Title (Smooth Scrolling Ticker)
    DisplayManager::drawScrollingText(g_media.title, 58, 30, TFT_W - 64, T.primary, 1);

    // Artist
    spr.setTextColor(T.secondary);
    spr.setTextSize(1);
    char artist[16]; strlcpy(artist, g_media.artist, sizeof(artist));
    spr.drawString(artist, 58, 46);

    spr.setTextColor(T.dim);
    spr.drawString(g_media.playing ? "Playing" : "Paused", 58, 60);

    // Progress Bar
    float pct = (g_media.duration > 0) ? (float)g_media.position / g_media.duration : 0.0f;
    DisplayManager::drawProgressBar(8, 80, TFT_W - 16, 6, pct, T.primary);

    char timebuf[20];
    snprintf(timebuf, sizeof(timebuf), "%u:%02u / %u:%02u",
             g_media.position / 60, g_media.position % 60,
             g_media.duration / 60, g_media.duration % 60);
    spr.setTextColor(T.dim);
    spr.drawString(timebuf, (TFT_W - strlen(timebuf) * 6) / 2, 92);

    spr.setTextColor(T.dim);
    spr.drawString("< nxt  hold< prv  > play", 2, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppMacros
// ══════════════════════════════════════════════════════════════════════════════
void AppMacros::onButtonLeft(bool isHold) {
    if (isHold) _sel = (_sel - 1 + 6) % 6;
    else        _sel = (_sel + 1) % 6;
}

void AppMacros::onButtonRight(bool isLong) {
    if (!g_cfg.macros[_sel].active) return;
    DisplayManager::showToast("Triggering macro...");
    NetworkManager::postAsync(g_cfg.macros[_sel].endpoint);
}

void AppMacros::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    DisplayManager::drawHeader("Macro Deck");

    for (int i = 0; i < 6; i++) {
        int16_t col = i % 2, row = i / 2;
        int16_t x = col * (TFT_W / 2) + 4;
        int16_t y = 24 + row * 42;
        bool sel = (i == _sel);
        bool act = g_cfg.macros[i].active;

        spr.fillRoundRect(x, y, TFT_W / 2 - 8, 38, 4,
                          sel ? T.primary : (act ? T.surface : T.bg));
        spr.drawRoundRect(x, y, TFT_W / 2 - 8, 38, 4, sel ? T.secondary : T.dim);

        spr.setTextColor(sel ? T.bg : (act ? T.primary : T.dim));
        spr.setTextSize(2);
        spr.drawString(act ? g_cfg.macros[i].icon : "?", x + 6, y + 4);

        spr.setTextSize(1);
        spr.setTextColor(sel ? T.bg : (act ? T.text : T.dim));
        char name[10]; strlcpy(name, g_cfg.macros[i].name, sizeof(name));
        spr.drawString(name, x + 4, y + 24);
    }
}

// ══════════════════════════════════════════════════════════════════════════════
// AppQuotes
// ══════════════════════════════════════════════════════════════════════════════
static const char* QUOTES_BANK[] = {
    "Focus on\nprogress,\nnot perfection.",
    "Done is better\nthan perfect.",
    "Simplicity is\nthe ultimate\nsophistication.",
    "Build things\nthat matter.",
    "Ship it.\nIterate fast.",
    "One step at\na time.",
    "Stay curious.\nKeep building.",
    "The code is\nnot the product.\nThe value is."
};
static const uint8_t QUOTE_COUNT = sizeof(QUOTES_BANK) / sizeof(QUOTES_BANK[0]);

void AppQuotes::onEnter() { _lastCycle = millis(); }

void AppQuotes::onButtonRight(bool isLong) {
    _idx = (_idx + 1) % QUOTE_COUNT;
    _lastCycle = millis();
}

void AppQuotes::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    // Auto cycle every 30s
    if (millis() - _lastCycle > 30000) {
        _idx = (_idx + 1) % QUOTE_COUNT;
        _lastCycle = millis();
    }

    DisplayManager::drawHeader("Inspiration");

    spr.drawRoundRect(4, 22, TFT_W - 8, 114, 4, T.surface);

    // Multi-line quote text
    spr.setTextColor(T.primary);
    spr.setTextSize(2);
    const char* q = QUOTES_BANK[_idx];
    char line[24];
    int16_t y = 36;
    const char* p = q;
    while (*p) {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? nl - p : strlen(p);
        strlcpy(line, p, min(len + 1, (size_t)24));
        int16_t x = (TFT_W - strlen(line) * 12) / 2;
        spr.drawString(line, max((int16_t)8, x), y);
        y += 20;
        if (!nl) break;
        p = nl + 1;
    }

    // Dots indicator
    int16_t dotY = TFT_H - 12;
    for (uint8_t i = 0; i < QUOTE_COUNT; i++) {
        uint16_t col = (i == _idx) ? T.primary : T.dim;
        spr.fillCircle(TFT_W / 2 - (QUOTE_COUNT * 6) / 2 + i * 6 + 3, dotY, 2, col);
    }
}
