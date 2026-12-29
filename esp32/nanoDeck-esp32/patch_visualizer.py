import sys

with open('src/apps/apps_tools.h', 'r') as f:
    content = f.read()

content = content.replace(
    'enum Mode : uint8_t { SPECTRUM_BARS, OSCILLOSCOPE, LISSAJOUS, MATRIX_WATERFALL, MODE_COUNT };',
    'enum Mode : uint8_t { SPECTRUM_BARS, OSCILLOSCOPE, LISSAJOUS, MATRIX_WATERFALL, RADIAL_EQ, PULSE_RINGS, MODE_COUNT };'
)

with open('src/apps/apps_tools.h', 'w') as f:
    f.write(content)

with open('src/apps/apps_tools.cpp', 'r') as f:
    content = f.read()

target = '''        // Animated falling digital rain / spectrogram effect
        for (int16_t dropY = wy + 4; dropY < wy + wh - 4; dropY += 6) {
            float noise = sinf(_phase * (ch + 1) + dropY * 0.1f);
            if (noise > 0.6f) {
                spr.fillRect(colX, dropY, 8, 4, T.primary);
            } else if (noise > 0.2f) {
                spr.fillRect(colX, dropY, 8, 4, T.secondary);
            }
        }
    }
}'''

replacement = '''        // Animated falling digital rain / spectrogram effect
        for (int16_t dropY = wy + 4; dropY < wy + wh - 4; dropY += 6) {
            float noise = sinf(_phase * (ch + 1) + dropY * 0.1f);
            if (noise > 0.6f) {
                spr.fillRect(colX, dropY, 8, 4, T.primary);
            } else if (noise > 0.2f) {
                spr.fillRect(colX, dropY, 8, 4, T.secondary);
            }
        }
    } else if (_mode == RADIAL_EQ) {
        DisplayManager::drawHeader("Radial EQ (DJ Deck)");
        const int16_t cx = TFT_W / 2, cy = 76, maxR = 48;
        spr.fillRect(4, 20, TFT_W - 8, 112, T.surface);
        spr.drawRect(4, 20, TFT_W - 8, 112, T.secondary);
        spr.fillCircle(cx, cy, 14, T.bg);
        spr.drawCircle(cx, cy, 14, T.accent);
        
        for (int i = 0; i < 20; i++) {
            float a = i * (6.2831853f / 20.0f);
            float harmonic = sinf(_phase * 2.0f + i * 0.4f) * 0.5f + 0.5f;
            int16_t barLen = 14 + (int16_t)(harmonic * (maxR - 14));
            
            int16_t x1 = cx + (int16_t)(16 * sinf(a));
            int16_t y1 = cy - (int16_t)(16 * cosf(a));
            int16_t x2 = cx + (int16_t)(barLen * sinf(a));
            int16_t y2 = cy - (int16_t)(barLen * cosf(a));
            
            spr.drawLine(x1, y1, x2, y2, (i % 2 == 0) ? T.primary : T.secondary);
            spr.drawLine(x1+1, y1, x2+1, y2, (i % 2 == 0) ? T.primary : T.secondary);
        }
        spr.setTextColor(T.primary);
        spr.setTextSize(1);
        spr.drawString("BASS", 8, 120);
        spr.setTextColor(T.secondary);
        spr.drawString("TREBLE", TFT_W - 44, 120);
    } else if (_mode == PULSE_RINGS) {
        DisplayManager::drawHeader("Sonic Pulse Rings");
        const int16_t cx = TFT_W / 2, cy = 76;
        spr.fillRect(4, 20, TFT_W - 8, 112, T.surface);
        spr.drawRect(4, 20, TFT_W - 8, 112, T.primary);
        
        for (int i = 0; i < 4; i++) {
            float offset = _phase * 15.0f - (i * 20.0f);
            while (offset > 60.0f) offset -= 60.0f;
            while (offset < 0.0f) offset += 60.0f;
            
            int16_t r = (int16_t)offset;
            if (r > 2) {
                uint16_t color = (i % 2 == 0) ? T.primary : T.secondary;
                if (r > 40) color = T.dim;
                spr.drawCircle(cx, cy, r, color);
                spr.drawCircle(cx, cy, r - 1, color);
            }
        }
    }
}'''

if target in content:
    content = content.replace(target, replacement)
    with open('src/apps/apps_tools.cpp', 'w') as f:
        f.write(content)
    print("Patched AppVisualizer")
else:
    print("Could not patch AppVisualizer")
