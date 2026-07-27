#ifndef THEME_H
#define THEME_H

#include <Arduino.h>

enum WorkstationTheme {
    THEME_NOTHING = 0,
    THEME_DARK_NORD = 1,
    THEME_RETRO = 2
};

struct ThemePalette {
    const char* name;
    const char* css_class;
    uint16_t bg;         // Main Screen Background (RGB565)
    uint16_t fg;         // Primary Crisp Text
    uint16_t accent;     // Progress Bars, Indicators, Graph Lines
    uint16_t secondary;  // Muted Sub-labels & Dotted Dividers
    uint16_t border;     // Card Outlines
    uint16_t highlight;  // Success values & Pressure Gauges
};

class ThemeManager {
private:
    WorkstationTheme currentTheme = THEME_NOTHING;

public:
    ThemeManager() {}

    void setTheme(WorkstationTheme t) {
        currentTheme = t;
    }

    void cycleTheme() {
        currentTheme = (WorkstationTheme)(((int)currentTheme + 1) % 3);
    }

    WorkstationTheme getTheme() const { return currentTheme; }

    ThemePalette getPalette() const {
        switch (currentTheme) {
            case THEME_DARK_NORD:
                // Polar Night Blue background with Frost Teal accents
                return { 
                    "DARK NORD", 
                    "nord", 
                    0x18CE, // #1E222A Deep Polar Night Blue
                    0xEF5D, // #ECEFF4 Snow Storm Crisp White
                    0x8435, // #88C0D0 Frost Teal Accent
                    0x52AA, // #5C6370 Muted Slate Gray
                    0x3A28, // #3B4252 Card Outline
                    0xA530  // #A3BE8C Aurora Green Highlight
                };

            case THEME_RETRO:
                // CRT Matrix Black with Phosphor Green & Neon Magenta accents
                return { 
                    "RETRO CRT", 
                    "retro", 
                    0x0000, // #000000 Deep CRT Black
                    0x07E0, // #00FF00 Bright Phosphor Green Text
                    0xF81F, // #FF00FF Neon Magenta Progress Accent
                    0x03C0, // #007700 Dim Matrix Green Subtext
                    0x0208, // #004411 CRT Outline Border
                    0xFD20  // #FFAA00 Amber Yellow Highlight
                };

            case THEME_NOTHING:
            default:
                // Authentic Nothing OS minimalist dark aesthetic
                return { 
                    "NOTHING OS", 
                    "nothing", 
                    0x0000, // #000000 Pitch Black
                    0xFFFF, // #FFFFFF Crisp Sharp White
                    0xE000, // #E60000 Signature Crimson Red Dot
                    0x7BEF, // #777777 Slate Gray Subtext & Grids
                    0x39E7, // #333333 Geometric Frame Border
                    0x07E0  // #00FF66 Clean Green Indicator
                };
        }
    }
};

extern ThemeManager themeManager;

#endif // THEME_H
