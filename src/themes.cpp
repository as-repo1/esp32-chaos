#include "../include/config.h"

const ThemePalette THEMES[THEME_COUNT] = {
    // THEME_CYBERPUNK
    {
        "Cyberpunk",
        RGB565( 10,  10,  20),  // bg — near black with blue tint
        RGB565(255,   0, 255),  // primary — neon magenta
        RGB565(  0, 255, 255),  // secondary — neon cyan
        RGB565(255, 220,   0),  // accent — electric yellow
        RGB565(255, 255, 255),  // text — white
        RGB565(130, 130, 150),  // dim — muted purple-grey
        RGB565( 25,  25,  50),  // surface — dark panel
    },
    // THEME_NATURE
    {
        "Nature",
        RGB565(  5,  15,   5),  // bg — deep forest black
        RGB565( 80, 200,  80),  // primary — leaf green
        RGB565(230, 180,  60),  // secondary — warm amber
        RGB565(100, 220, 100),  // accent — bright green
        RGB565(240, 240, 220),  // text — warm white
        RGB565(130, 160, 130),  // dim — sage grey
        RGB565( 15,  35,  15),  // surface — dark green panel
    },
    // THEME_MINIMAL
    {
        "Minimal",
        RGB565( 18,  18,  22),  // bg — charcoal
        RGB565(220, 220, 220),  // primary — near white
        RGB565(160, 160, 160),  // secondary — medium grey
        RGB565(100, 180, 255),  // accent — cool blue
        RGB565(255, 255, 255),  // text — white
        RGB565( 90,  90,  95),  // dim — dark grey
        RGB565( 32,  32,  38),  // surface — slightly lighter charcoal
    },
    // THEME_RETRO
    {
        "Retro",
        RGB565(  0,   0,   0),  // bg — pure black (CRT)
        RGB565(255, 165,   0),  // primary — amber
        RGB565(  0, 200,   0),  // secondary — phosphor green
        RGB565(255, 255,   0),  // accent — yellow
        RGB565(255, 165,   0),  // text — amber
        RGB565(140,  90,   0),  // dim — dark amber
        RGB565( 15,  10,   0),  // surface — very dark amber
    },
};
