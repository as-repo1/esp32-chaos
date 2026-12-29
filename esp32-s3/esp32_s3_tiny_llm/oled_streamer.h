#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

// Number of visible lines and max characters per line on 128x64 display
#define OLED_MAX_LINES 6
#define OLED_LINE_LEN  22

class OLEDStreamer {
public:
    OLEDStreamer(U8G2& display) : u8g2(display), curLine(0), curCol(0) {
        clearStream();
    }

    void begin() {
        u8g2.begin();
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.clearBuffer();
        u8g2.sendBuffer();
    }

    void clearStream() {
        for (int i = 0; i < OLED_MAX_LINES; i++) {
            lines[i][0] = '\0';
        }
        curLine = 0;
        curCol = 0;
    }

    // Append word or piece with word wrapping and auto-scroll
    void appendPiece(const char* piece) {
        if (!piece) return;

        for (const char* p = piece; *p != '\0'; p++) {
            char c = *p;

            if (c == '\n') {
                newLine();
                continue;
            }

            // Word wrap on spaces if near edge
            if (c == ' ' && curCol >= OLED_LINE_LEN - 4) {
                newLine();
                continue;
            }

            if (curCol >= OLED_LINE_LEN - 1) {
                newLine();
            }

            lines[curLine][curCol++] = c;
            lines[curLine][curCol] = '\0';
        }
        render();
    }

    void render() {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_6x10_tf);
        for (int i = 0; i < OLED_MAX_LINES; i++) {
            if (lines[i][0] != '\0') {
                u8g2.drawStr(1, 10 + i * 10, lines[i]);
            }
        }
        u8g2.sendBuffer();
    }

    // Quest Category / Prompt Selector Menu
    void showQuestMenu(int currentIdx, int totalQuests, const char* category, const char* title) {
        u8g2.clearBuffer();
        
        // Header
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.drawStr(2, 9, "=== AI ADVENTURE ===");
        u8g2.drawHLine(0, 11, 128);

        // Category Tag
        char catHeader[32];
        snprintf(catHeader, sizeof(catHeader), "[%d/%d] %s", currentIdx + 1, totalQuests, category);
        u8g2.drawStr(2, 23, catHeader);

        // Quest Title Box
        u8g2.drawFrame(2, 26, 124, 23);
        u8g2.drawStr(6, 40, title);

        // Instructions
        u8g2.setFont(u8g2_font_4x6_tr);
        u8g2.drawStr(2, 56, "[CLICK] Next Quest");
        u8g2.drawStr(2, 63, "[HOLD]  Embark & Generate");

        u8g2.sendBuffer();
    }

    // Interactive Choice Screen (A or B)
    void showChoices(const char* question, const char* choiceA, const char* choiceB, int selectedChoice) {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_6x10_tf);

        // Title
        u8g2.drawStr(2, 9, question);
        u8g2.drawHLine(0, 11, 128);

        // Option A Box
        if (selectedChoice == 0) {
            u8g2.drawBox(2, 14, 124, 18);
            u8g2.setDrawColor(0);
            u8g2.drawStr(5, 27, choiceA);
            u8g2.setDrawColor(1);
        } else {
            u8g2.drawFrame(2, 14, 124, 18);
            u8g2.drawStr(5, 27, choiceA);
        }

        // Option B Box
        if (selectedChoice == 1) {
            u8g2.drawBox(2, 34, 124, 18);
            u8g2.setDrawColor(0);
            u8g2.drawStr(5, 47, choiceB);
            u8g2.setDrawColor(1);
        } else {
            u8g2.drawFrame(2, 34, 124, 18);
            u8g2.drawStr(5, 47, choiceB);
        }

        // Footer instructions
        u8g2.setFont(u8g2_font_4x6_tr);
        u8g2.drawStr(2, 60, "[CLICK] Toggle A/B");
        u8g2.drawStr(65, 60, "[HOLD] Decide!");

        u8g2.sendBuffer();
    }

    void showStats(int tokens, float durationSec, float tokPerSec) {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.drawStr(4, 12, "-- CHAPTER DONE --");
        u8g2.drawHLine(0, 15, 128);

        char buf[32];
        snprintf(buf, sizeof(buf), "Tokens:   %d", tokens);
        u8g2.drawStr(4, 29, buf);

        snprintf(buf, sizeof(buf), "Time:     %.2fs", durationSec);
        u8g2.drawStr(4, 42, buf);

        snprintf(buf, sizeof(buf), "Speed:    %.1f tok/s", tokPerSec);
        u8g2.drawStr(4, 55, buf);

        u8g2.setFont(u8g2_font_4x6_tr);
        u8g2.drawStr(18, 63, "[Click for Next Choice]");
        u8g2.sendBuffer();
    }

    void showMessage(const char* title, const char* msg) {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.drawStr(4, 14, title);
        u8g2.drawHLine(0, 18, 128);
        u8g2.drawStr(4, 38, msg);
        u8g2.sendBuffer();
    }

private:
    U8G2& u8g2;
    char lines[OLED_MAX_LINES][OLED_LINE_LEN + 1];
    int curLine;
    int curCol;

    void newLine() {
        if (curLine < OLED_MAX_LINES - 1) {
            curLine++;
        } else {
            // Scroll lines up
            for (int i = 0; i < OLED_MAX_LINES - 1; i++) {
                strcpy(lines[i], lines[i + 1]);
            }
            lines[OLED_MAX_LINES - 1][0] = '\0';
        }
        curCol = 0;
        lines[curLine][0] = '\0';
    }
};
