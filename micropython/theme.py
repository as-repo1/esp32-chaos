# ==============================================================================
# 🎨 DYNAMIC MULTI-THEME ENGINE FOR MICROPYTHON WORKSTATION
# ==============================================================================

THEME_NOTHING   = 0
THEME_DARK_NORD = 1
THEME_RETRO     = 2

class ThemePalette:
    def __init__(self, name, css_class, bg, fg, accent, secondary, border, highlight):
        self.name      = name
        self.css_class = css_class
        self.bg        = bg        # Screen Background Color (RGB565)
        self.fg        = fg        # Primary Text Color
        self.accent    = accent    # Progress Bars & Signature Dots
        self.secondary = secondary # Muted Sub-labels & Divider Grids
        self.border    = border    # Card Outlines
        self.highlight = highlight # Barometric Readouts & Success Stats

class ThemeManager:
    def __init__(self):
        self.current_theme = THEME_NOTHING
        self._palettes = {
            THEME_NOTHING: ThemePalette(
                name="NOTHING OS",
                css_class="nothing",
                bg=0x0000,        # Pitch Black #000000
                fg=0xFFFF,        # Crisp White #FFFFFF
                accent=0xE000,    # Crimson Red #E60000
                secondary=0x7BEF, # Slate Gray #777777
                border=0x39E7,    # Geometric Dark Gray #333333
                highlight=0x07E0  # Bright Green #00FF66
            ),
            THEME_DARK_NORD: ThemePalette(
                name="DARK NORD",
                css_class="nord",
                bg=0x18CE,        # Deep Polar Night Blue #1E222A
                fg=0xEF5D,        # Snow Storm White #ECEFF4
                accent=0x8435,    # Frost Teal Accent #88C0D0
                secondary=0x52AA, # Muted Slate Gray #5C6370
                border=0x3A28,    # Card Outline #3B4252
                highlight=0xA530  # Aurora Green #A3BE8C
            ),
            THEME_RETRO: ThemePalette(
                name="RETRO CRT",
                css_class="retro",
                bg=0x0000,        # Deep CRT Black #000000
                fg=0x07E0,        # Bright Phosphor Green #00FF00
                accent=0xF81F,    # Neon Magenta #FF00FF
                secondary=0x03C0, # Dim Matrix Green #007700
                border=0x0208,    # CRT Green Border #004411
                highlight=0xFD20  # Amber Yellow #FFAA00
            )
        }

    def set_theme(self, theme_idx):
        if theme_idx in self._palettes:
            self.current_theme = theme_idx
            print(f"[THEME] Active workstation theme switched to: {self.get_palette().name}")

    def cycle_theme(self):
        self.current_theme = (self.current_theme + 1) % 3
        print(f"[THEME] Cycled to: {self.get_palette().name}")

    def get_theme(self):
        return self.current_theme

    def get_palette(self):
        return self._palettes[self.current_theme]

# Global single instance of ThemeManager
theme_manager = ThemeManager()
