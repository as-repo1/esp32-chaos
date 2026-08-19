#include "app_tasks.h"
#include "../display/tft_engine.h"
#include "../storage/config_store.h"
#include "../ui/toast.h"
#include "../../include/config.h"

void AppTasks::onEnter() { _sel = 0; }

void AppTasks::_save() {
    if (xSemaphoreTake(g_cfgMtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        ConfigStore::save(g_cfg);
        xSemaphoreGive(g_cfgMtx);
    }
}

void AppTasks::onButtonLeft(bool isDouble) {
    if (g_cfg.taskCount == 0) return;
    if (!isDouble) _sel = (_sel + 1) % g_cfg.taskCount;
    else           _sel = (_sel - 1 + g_cfg.taskCount) % g_cfg.taskCount;
}

void AppTasks::onButtonRight(bool isLong) {
    if (g_cfg.taskCount == 0) return;
    g_cfg.taskDone[_sel] = !g_cfg.taskDone[_sel];
    Toast::show(g_cfg.taskDone[_sel] ? "Task done!" : "Task undone");
    _save();
}

void AppTasks::renderTFT(TFT_eSPI& tft) {
    const ThemePalette& T = theme();
    TftEngine::fillScreen();

    // Header with progress
    uint8_t done = 0;
    for (int i = 0; i < g_cfg.taskCount; i++) if (g_cfg.taskDone[i]) done++;
    char hdr[32];
    snprintf(hdr, sizeof hdr, "Tasks %d/%d", done, g_cfg.taskCount);
    TftEngine::drawHeader(hdr);

    // Progress bar
    float pct = g_cfg.taskCount > 0 ? (float)done / g_cfg.taskCount : 0.0f;
    TftEngine::drawProgressBar(4, 20, TFT_W - 8, 5, pct, T.secondary);

    if (g_cfg.taskCount == 0) {
        tft.setTextColor(T.dim);
        tft.setTextSize(1);
        tft.drawString("No tasks yet.", 4, 80);
        tft.drawString("Add via web dashboard.", 4, 92);
        return;
    }

    // Task list (show up to 6 items, scroll around _sel)
    uint8_t start = (_sel > 2) ? _sel - 2 : 0;
    for (uint8_t i = start; i < g_cfg.taskCount && i < start + 6; i++) {
        int16_t y = 30 + (i - start) * 20;
        bool sel  = (i == (uint8_t)_sel);

        tft.fillRoundRect(2, y, TFT_W - 4, 18, 3, sel ? T.primary : T.surface);
        tft.drawRoundRect(2, y, TFT_W - 4, 18, 3, sel ? T.secondary : T.dim);

        // Checkbox
        uint16_t cbCol = g_cfg.taskDone[i] ? T.secondary : T.dim;
        tft.drawRect(6, y + 4, 10, 10, cbCol);
        if (g_cfg.taskDone[i]) {
            tft.fillRect(8, y + 6, 6, 6, cbCol);
        }

        // Task text
        tft.setTextSize(1);
        tft.setTextColor(sel ? T.bg : (g_cfg.taskDone[i] ? T.dim : T.text));
        char label[20];
        strlcpy(label, g_cfg.tasks[i], 20);
        tft.drawString(label, 20, y + 5);
    }
}

void AppTasks::renderOLED(Adafruit_SSD1306& oled) {
    if (g_cfg.taskCount == 0) return;
    uint8_t done = 0;
    for (int i = 0; i < g_cfg.taskCount; i++) if (g_cfg.taskDone[i]) done++;
    oled.setCursor(0, 42);
    char buf[24];
    snprintf(buf, sizeof buf, "Tasks: %d/%d done", done, g_cfg.taskCount);
    oled.print(buf);
}
