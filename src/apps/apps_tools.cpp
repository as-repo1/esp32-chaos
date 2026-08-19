#include "apps_tools.h"
#include "../display/display_manager.h"
#include "../net/network_manager.h"



#include "../net/ble_media.h"

// ══════════════════════════════════════════════════════════════════════════════
// AppMedia (Retro Stereo Cassette Deck & Bluetooth Remote)
// ══════════════════════════════════════════════════════════════════════════════
static float _cassetteReelAngle = 0.0f;
static float _vuNeedleL = 0.3f;
static float _vuNeedleR = 0.35f;
static uint8_t _lastBtnAction = 0; // 1: Prev, 2: Next, 3: Play, 4: VolUp
static uint32_t _lastBtnActionTime = 0;

static void postMediaAction(const char* action) {
    if (!g_cfg.serverEnabled) return;
    char ep[128];
    snprintf(ep, sizeof(ep), "http://%s:%d/api/media/%s", g_cfg.serverIP, g_cfg.serverPort, action);
    NetworkManager::postAsync(ep);
}

void AppMedia::onEnter() {
    BleMedia::begin();
}

void AppMedia::onButtonLeft(bool isHold) {
    if (isHold) {
        BleMedia::nextTrack();
        postMediaAction("next");
        _lastBtnAction = 2; // Next
        DisplayManager::showToast("Next Track >>|");
    } else {
        BleMedia::prevTrack();
        postMediaAction("prev");
        _lastBtnAction = 1; // Prev
        DisplayManager::showToast("Prev Track |<<");
    }
    _lastBtnActionTime = millis();
}

void AppMedia::onButtonRight(bool isLong) {
    if (isLong) {
        _theme = (_theme + 1) % 3;
        const char* names[] = {"Cassette Deck", "Vinyl Record", "Modern Minimal"};
        DisplayManager::showToast(names[_theme]);
        _lastBtnAction = 4; // Theme switch
    } else {
        BleMedia::playPause();
        postMediaAction("toggle");
        _lastBtnAction = 3; // Play/Pause
        DisplayManager::showToast("Play/Pause [>||]");
    }
    _lastBtnActionTime = millis();
}

void AppMedia::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();
    bool bleOk = BleMedia::isConnected();

    if (_theme == 0) {
        // ── 1. Stereo Cassette Header: Brand & Status ────────────────────────────
        spr.fillRect(0, 0, TFT_W, 16, T.surface);
        spr.drawFastHLine(0, 16, TFT_W, T.dim);

        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString("STEREO Hi-Fi", 4, 4);

        spr.fillCircle(TFT_W - 54, 8, 3, bleOk ? T.secondary : T.accent);
        spr.setTextColor(bleOk ? T.secondary : T.dim);
        spr.drawString(bleOk ? "BT:LINK" : "BT:PAIR", TFT_W - 46, 4);

        // ── 2. The Vintage Cassette Tape Shell (y = 19 .. 95, h = 77) ────────────
        const int16_t tapeX = 4;
        const int16_t tapeY = 19;
        const int16_t tapeW = TFT_W - 8;
        const int16_t tapeH = 76;

        // Outer plastic shell
        spr.fillRoundRect(tapeX, tapeY, tapeW, tapeH, 4, T.surface);
        spr.drawRoundRect(tapeX, tapeY, tapeW, tapeH, 4, T.dim);
        spr.drawRoundRect(tapeX + 1, tapeY + 1, tapeW - 2, tapeH - 2, 3, T.primary);

        // 4 Corner Screws
        spr.drawPixel(tapeX + 3, tapeY + 3, T.dim);
        spr.drawPixel(tapeX + tapeW - 4, tapeY + 3, T.dim);
        spr.drawPixel(tapeX + 3, tapeY + tapeH - 4, T.dim);
        spr.drawPixel(tapeX + tapeW - 4, tapeY + tapeH - 4, T.dim);

        // Top Label Strip (A-SIDE / Track Title)
        spr.fillRoundRect(tapeX + 6, tapeY + 5, tapeW - 12, 16, 2, T.bg);
        spr.drawRoundRect(tapeX + 6, tapeY + 5, tapeW - 12, 16, 2, T.dim);

        spr.setTextColor(T.accent);
        spr.setTextSize(1);
        spr.drawString("A", tapeX + 9, tapeY + 9);

        if (g_media.available && g_media.title[0]) {
            DisplayManager::drawScrollingText(g_media.title, tapeX + 22, tapeY + 9, tapeW - 30, T.primary, 1);
        } else {
            spr.setTextColor(bleOk ? T.primary : T.dim);
            spr.drawString(bleOk ? "BLUETOOTH AUDIO" : "CrO2 TYPE-II 90", tapeX + 20, tapeY + 9);
        }

        // Center Acrylic Tape Window
        const int16_t winX = tapeX + 10;
        const int16_t winY = tapeY + 24;
        const int16_t winW = tapeW - 20;
        const int16_t winH = 34;
        spr.fillRoundRect(winX, winY, winW, winH, 3, T.bg);
        spr.drawRoundRect(winX, winY, winW, winH, 3, T.secondary);

        // Dynamic Spool Spin Physics
        if (bleOk || g_media.playing) {
            _cassetteReelAngle += 0.18f;
            if (_cassetteReelAngle > 6.28318f) _cassetteReelAngle -= 6.28318f;
        }

        int16_t lSpoolX = winX + 18;
        int16_t rSpoolX = winX + winW - 18;
        int16_t spoolY  = winY + winH / 2;

        // Dark tape winding packs
        spr.fillCircle(lSpoolX, spoolY, 13, T.surface);
        spr.fillCircle(rSpoolX, spoolY, 11, T.surface);

        // Inner White Cog Wheels
        spr.fillCircle(lSpoolX, spoolY, 6, T.primary);
        spr.fillCircle(rSpoolX, spoolY, 6, T.primary);
        spr.fillCircle(lSpoolX, spoolY, 2, T.bg);
        spr.fillCircle(rSpoolX, spoolY, 2, T.bg);

        // 6 Rotating Cog Teeth
        for (int i = 0; i < 6; i++) {
            float a = _cassetteReelAngle + i * (3.14159f / 3.0f);
            int16_t lx = lSpoolX + (int16_t)(5.0f * cos(a));
            int16_t ly = spoolY  + (int16_t)(5.0f * sin(a));
            spr.drawPixel(lx, ly, T.bg);

            float ar = -_cassetteReelAngle + i * (3.14159f / 3.0f);
            int16_t rx = rSpoolX + (int16_t)(5.0f * cos(ar));
            int16_t ry = spoolY  + (int16_t)(5.0f * sin(ar));
            spr.drawPixel(rx, ry, T.bg);
        }

        // Center Tape Bridge Window & Counter
        spr.drawFastHLine(winX + 32, winY + winH - 6, winW - 64, T.dim);
        spr.fillRect(winX + winW / 2 - 10, winY + 6, 20, 9, T.surface);
        spr.drawRect(winX + winW / 2 - 10, winY + 6, 20, 9, T.dim);
        spr.setTextColor(T.text);
        char cnt[6];
        snprintf(cnt, sizeof(cnt), "%03d", (int)(millis() / 800) % 999);
        spr.drawString(cnt, winX + winW / 2 - 9, winY + 7);

        // Lower Trapezoid Base Plate
        spr.drawLine(tapeX + 16, tapeY + tapeH - 12, tapeX + tapeW - 16, tapeY + tapeH - 12, T.dim);
        spr.drawLine(tapeX + 22, tapeY + tapeH - 4, tapeX + tapeW - 22, tapeY + tapeH - 4, T.secondary);

    } else if (_theme == 1) {
        // ── Theme 1: Vinyl Record Player ─────────────────────────────────────
        DisplayManager::drawHeader("Vinyl Turntable");
        const int16_t cx = TFT_W / 2;
        const int16_t cy = 56;
        const int16_t rOut = 36;
        
        // Platter base
        spr.fillCircle(cx, cy, rOut + 2, T.surface);
        // Vinyl Record
        spr.fillCircle(cx, cy, rOut, T.bg);
        // Grooves
        spr.drawCircle(cx, cy, rOut - 4, T.dim);
        spr.drawCircle(cx, cy, rOut - 10, T.dim);
        spr.drawCircle(cx, cy, rOut - 16, T.dim);
        
        if (bleOk || g_media.playing) {
            _cassetteReelAngle += 0.08f;
            if (_cassetteReelAngle > 6.28318f) _cassetteReelAngle -= 6.28318f;
        }
        
        // Label
        spr.fillCircle(cx, cy, 12, T.primary);
        spr.fillCircle(cx, cy, 4, T.secondary);
        spr.fillCircle(cx, cy, 1, T.bg);
        
        // Tonearm
        float armAngle = (bleOk || g_media.playing) ? 0.3f : 0.8f;
        int16_t armBaseX = TFT_W - 16;
        int16_t armBaseY = 24;
        spr.fillCircle(armBaseX, armBaseY, 6, T.surface);
        spr.fillCircle(armBaseX, armBaseY, 3, T.accent);
        
        int16_t headX = armBaseX - (int16_t)(32.0f * cos(armAngle));
        int16_t headY = armBaseY + (int16_t)(32.0f * sin(armAngle));
        spr.drawLine(armBaseX, armBaseY, headX, headY, T.dim);
        spr.fillCircle(headX, headY, 3, T.secondary);
        
        if (g_media.available && g_media.title[0]) {
            DisplayManager::drawScrollingText(g_media.title, 8, 16, TFT_W - 32, T.primary, 1);
        }

    } else {
        // ── Theme 2: Modern Minimal Player ───────────────────────────────────
        DisplayManager::drawHeader("Media Player");
        
        spr.fillRoundRect(8, 24, TFT_W - 16, 64, 6, T.surface);
        
        if (g_media.available && g_media.title[0]) {
            spr.setTextSize(2);
            spr.setTextColor(T.primary);
            DisplayManager::drawScrollingText(g_media.title, 14, 32, TFT_W - 28, T.primary, 2);
            
            if (g_media.artist[0]) {
                spr.setTextSize(1);
                spr.setTextColor(T.secondary);
                spr.drawString(g_media.artist, 14, 52);
            }
        } else {
            spr.setTextSize(1);
            spr.setTextColor(T.dim);
            spr.drawString("No Media Playing", 14, 46);
        }
        
        // Progress bar (fake/pulsing if no actual position)
        int16_t barW = TFT_W - 32;
        spr.drawFastHLine(16, 76, barW, T.dim);
        int16_t fill = (bleOk || g_media.playing) ? (int16_t)((sin(millis() * 0.002f) + 1.0f) * 0.5f * barW) : 0;
        if (fill > 0) spr.drawFastHLine(16, 76, fill, T.secondary);
        spr.fillCircle(16 + fill, 76, 3, T.primary);
    }

    // ── 3. Dual Analog VU Needle Meters (y = 98 .. 122, h = 24) ──────────────
    static uint32_t lastVuUpdate = 0;
    if (millis() - lastVuUpdate > 30) {
        lastVuUpdate = millis();
        if (bleOk) {
            float targetL = 0.2f + 0.6f * ((sin(millis() * 0.008f) + 1.0f) * 0.5f);
            float targetR = 0.2f + 0.6f * ((cos(millis() * 0.009f + 0.4f) + 1.0f) * 0.5f);
            _vuNeedleL += (targetL - _vuNeedleL) * 0.35f;
            _vuNeedleR += (targetR - _vuNeedleR) * 0.35f;
        } else {
            _vuNeedleL += (0.05f - _vuNeedleL) * 0.2f;
            _vuNeedleR += (0.05f - _vuNeedleR) * 0.2f;
        }
    }

    const int16_t vuW = 56;
    const int16_t vuH = 23;
    const int16_t vuY = 98;

    // Left Meter (Ch L)
    spr.fillRoundRect(5, vuY, vuW, vuH, 3, T.surface);
    spr.drawRoundRect(5, vuY, vuW, vuH, 3, T.dim);
    spr.drawFastHLine(9, vuY + 12, vuW - 8, T.dim);
    spr.setTextColor(T.dim);
    spr.drawString("L", 8, vuY + 2);
    spr.drawString("dB", 42, vuY + 2);
    float needleRadL = 3.14159f * (0.85f - _vuNeedleL * 0.70f);
    int16_t nLTopX = 5 + vuW / 2 + (int16_t)(16.0f * cos(needleRadL));
    int16_t nLTopY = vuY + vuH - 3 - (int16_t)(16.0f * sin(needleRadL));
    spr.drawLine(5 + vuW / 2, vuY + vuH - 2, nLTopX, nLTopY, (_vuNeedleL > 0.65f) ? T.accent : T.secondary);

    // Right Meter (Ch R)
    spr.fillRoundRect(67, vuY, vuW, vuH, 3, T.surface);
    spr.drawRoundRect(67, vuY, vuW, vuH, 3, T.dim);
    spr.drawFastHLine(71, vuY + 12, vuW - 8, T.dim);
    spr.setTextColor(T.dim);
    spr.drawString("R", 70, vuY + 2);
    spr.drawString("dB", 104, vuY + 2);
    float needleRadR = 3.14159f * (0.85f - _vuNeedleR * 0.70f);
    int16_t nRTopX = 67 + vuW / 2 + (int16_t)(16.0f * cos(needleRadR));
    int16_t nRTopY = vuY + vuH - 3 - (int16_t)(16.0f * sin(needleRadR));
    spr.drawLine(67 + vuW / 2, vuY + vuH - 2, nRTopX, nRTopY, (_vuNeedleR > 0.65f) ? T.accent : T.secondary);

    // ── 4. Illuminated Deck Control Badges (y = 125 .. 158) ───────────────────
    bool flashActive = (millis() - _lastBtnActionTime < 350);

    const int16_t btnY = 125;
    const int16_t btnH = 16;

    // [|< PREV] (Left Tap)
    bool prevFlash = flashActive && (_lastBtnAction == 1);
    spr.fillRoundRect(4, btnY, 36, btnH, 2, prevFlash ? T.primary : T.surface);
    spr.drawRoundRect(4, btnY, 36, btnH, 2, prevFlash ? T.secondary : T.dim);
    spr.setTextColor(prevFlash ? T.bg : T.text);
    spr.drawString("|< PREV", 6, btnY + 4);

    // [>|| PLAY] (Right Tap)
    bool playFlash = flashActive && (_lastBtnAction == 3);
    spr.fillRoundRect(44, btnY, 40, btnH, 2, playFlash ? T.secondary : T.primary);
    spr.drawRoundRect(44, btnY, 40, btnH, 2, playFlash ? T.primary : T.secondary);
    spr.setTextColor(playFlash ? T.bg : T.bg);
    spr.drawString(">|| PLAY", 47, btnY + 4);

    // [NEXT >|] (Left Hold)
    bool nextFlash = flashActive && (_lastBtnAction == 2);
    spr.fillRoundRect(88, btnY, 36, btnH, 2, nextFlash ? T.primary : T.surface);
    spr.drawRoundRect(88, btnY, 36, btnH, 2, nextFlash ? T.secondary : T.dim);
    spr.setTextColor(nextFlash ? T.bg : T.text);
    spr.drawString("NEXT >|", 90, btnY + 4);

    // Bottom Navigation Help Row
    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("Hold>: STYLE |  BB: Exit", 4, 147);
}

// ══════════════════════════════════════════════════════════════════════════════
// AppVisualizer (Real-Time Audio Spectrum & Waveform Oscilloscope)
// ══════════════════════════════════════════════════════════════════════════════
void AppVisualizer::onButtonLeft(bool isHold) {
    if (isHold) {
        _mode = (Mode)((_mode + MODE_COUNT - 1) % MODE_COUNT);
    } else {
        _mode = (Mode)((_mode + 1) % MODE_COUNT);
    }
    const char* modeNames[] = { "16-Band Spectrum", "CRT Oscilloscope", "Lissajous X-Y", "Waterfall Cascade" };
    DisplayManager::showToast(modeNames[_mode]);
}

void AppVisualizer::onButtonRight(bool isLong) {
    if (isLong) {
        _freeze = !_freeze;
        DisplayManager::showToast(_freeze ? "PAUSED / HOLD" : "LIVE CAPTURE");
    } else {
        _speed = (_speed + 1) % 3;
        const char* spdNames[] = { "Speed: 0.5x", "Speed: 1.0x", "Speed: 2.0x" };
        DisplayManager::showToast(spdNames[_speed]);
    }
}

void AppVisualizer::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    float spdMult = (_speed == 0) ? 0.04f : ((_speed == 1) ? 0.08f : 0.16f);
    if (!_freeze) _phase += spdMult;

    if (_mode == SPECTRUM_BARS) {
        DisplayManager::drawHeader("Spectrum 16-Band");

        const int16_t plotX = 4, plotY = 20, plotW = TFT_W - 8, plotH = 112;
        spr.fillRect(plotX, plotY, plotW, plotH, T.surface);
        spr.drawRect(plotX, plotY, plotW, plotH, T.primary);
        spr.drawRect(plotX + 1, plotY + 1, plotW - 2, plotH - 2, T.dim);

        // Subdivisions & dB Grid
        for (int16_t gy = plotY + 22; gy < plotY + plotH - 10; gy += 24) {
            spr.drawFastHLine(plotX + 2, gy, plotW - 4, T.bg);
        }

        // 16 Frequency Equalizer Bars
        const int16_t barW = 5;
        const int16_t gap = 2;
        const int16_t startX = plotX + 6;
        const int16_t baseLineY = plotY + plotH - 16;

        for (uint8_t i = 0; i < 16; i++) {
            float harmonic = sinf(_phase * (1.2f + i * 0.18f)) * 0.45f + 0.55f;
            harmonic += cosf(_phase * (0.8f - i * 0.08f) + i) * 0.35f;
            if (harmonic < 0.05f) harmonic = 0.05f;
            if (harmonic > 1.0f)  harmonic = 1.0f;

            float targetH = harmonic * (plotH - 28);
            if (!_freeze) {
                if (targetH > _peaks[i]) _peaks[i] = targetH;
                else _peaks[i] = max(0.0f, _peaks[i] - 1.2f);
            }

            int16_t bx = startX + i * (barW + gap);
            int16_t bh = (int16_t)targetH;
            int16_t by = baseLineY - bh;

            uint16_t barCol = (i < 5) ? T.accent : ((i < 11) ? T.primary : T.secondary);

            // Equalizer Bar Fill
            spr.fillRect(bx, by, barW, bh, barCol);
            spr.drawRect(bx, by, barW, bh, T.bg);

            // Floating Peak Cap
            int16_t peakY = baseLineY - (int16_t)_peaks[i] - 2;
            if (peakY >= plotY + 4) {
                spr.drawFastHLine(bx, peakY, barW, TFT_WHITE);
            }
        }

        // Bass / Mid / Treble Frequency Legend at Bottom
        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString("BASS", plotX + 6, baseLineY + 4);
        spr.setTextColor(T.primary);
        spr.drawString("MID", plotX + 48, baseLineY + 4);
        spr.setTextColor(T.secondary);
        spr.drawString("TREBLE", plotX + 78, baseLineY + 4);

    } else if (_mode == OSCILLOSCOPE) {
        DisplayManager::drawHeader("Oscilloscope CRT");

        const int16_t ox = 4, oy = 20, ow = TFT_W - 8, oh = 112;
        spr.fillRect(ox, oy, ow, oh, T.surface);
        spr.drawRect(ox, oy, ow, oh, T.primary);

        // Center Reticle & CRT Grid
        int16_t cx = ox + ow / 2, cy = oy + oh / 2;
        for (int16_t gx = ox + 15; gx < ox + ow - 4; gx += 15) spr.drawFastVLine(gx, oy + 2, oh - 4, T.bg);
        for (int16_t gy = oy + 14; gy < oy + oh - 4; gy += 14) spr.drawFastHLine(ox + 2, gy, ow - 4, T.bg);

        spr.drawFastHLine(ox + 2, cy, ow - 4, T.dim);
        spr.drawFastVLine(cx, oy + 2, oh - 4, T.dim);

        // Dual-Harmonic Phosphor Waveform
        int16_t prevX = -1, prevY = -1;
        for (int16_t x = 0; x < ow - 4; x++) {
            float t = (float)x * 0.08f + _phase * 3.0f;
            float wave = sinf(t) * 28.0f + sinf(t * 2.3f + _phase) * 12.0f;
            int16_t px = ox + 2 + x;
            int16_t py = cy + (int16_t)wave;

            if (py < oy + 2) py = oy + 2;
            if (py > oy + oh - 3) py = oy + oh - 3;

            if (prevX >= 0) {
                spr.drawLine(prevX, prevY, px, py, T.secondary);
                spr.drawLine(prevX, prevY + 1, px, py + 1, T.primary);
            }
            prevX = px;
            prevY = py;
        }

        // Oscilloscope Telemetry Overlay
        spr.setTextSize(1);
        spr.setTextColor(T.primary);
        spr.drawString("1.0ms/div", ox + 6, oy + 6);
        spr.setTextColor(T.secondary);
        spr.drawString("1.42Vpp", ox + ow - 48, oy + 6);

    } else if (_mode == LISSAJOUS) {
        DisplayManager::drawHeader("Phase Scope X/Y");

        const int16_t lx = 4, ly = 20, lw = TFT_W - 8, lh = 112;
        spr.fillRect(lx, ly, lw, lh, T.surface);
        spr.drawRect(lx, ly, lw, lh, T.secondary);

        int16_t cx = lx + lw / 2, cy = ly + lh / 2;
        spr.drawCircle(cx, cy, 46, T.dim);
        spr.drawCircle(cx, cy, 24, T.bg);
        spr.drawFastHLine(cx - 46, cy, 92, T.dim);
        spr.drawFastVLine(cx, cy - 46, 92, T.dim);

        // 3:2 Harmonic Lissajous Curve
        int16_t prevX = -1, prevY = -1;
        for (int16_t deg = 0; deg <= 360; deg += 4) {
            float rad = deg * 0.0174533f;
            int16_t px = cx + (int16_t)(sinf(rad * 3.0f + _phase) * 40.0f);
            int16_t py = cy + (int16_t)(cosf(rad * 2.0f) * 40.0f);

            if (prevX >= 0) {
                spr.drawLine(prevX, prevY, px, py, T.primary);
            }
            prevX = px;
            prevY = py;
        }

        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString("Phase: 3:2", lx + 6, ly + 6);

    } else if (_mode == MATRIX_WATERFALL) {
        DisplayManager::drawHeader("Cascade Spectrogram");

        const int16_t wx = 4, wy = 20, ww = TFT_W - 8, wh = 112;
        spr.fillRect(wx, wy, ww, wh, T.surface);
        spr.drawRect(wx, wy, ww, wh, T.primary);

        // 10 Frequency Channels Cascade
        for (uint8_t ch = 0; ch < 10; ch++) {
            int16_t colX = wx + 6 + ch * 11;
            for (uint8_t row = 0; row < 9; row++) {
                float intensity = sinf(_phase * 2.0f + ch * 0.6f + row * 0.7f);
                if (intensity > 0.3f) {
                    int16_t dotY = wy + 8 + row * 11;
                    uint16_t c = (intensity > 0.8f) ? TFT_WHITE : ((intensity > 0.5f) ? T.primary : T.secondary);
                    spr.fillRoundRect(colX, dotY, 8, 8, 2, c);
                }
            }
        }
    }

    // Bottom Navigation Help Row
    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("< mode  > spd  hold> pause", 4, TFT_H - 10);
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

    char hdr[32];
    snprintf(hdr, sizeof(hdr), "Quotes [%d/%d]", _idx + 1, QUOTE_COUNT);
    DisplayManager::drawHeader(hdr);

    // Square Outer Card Frame (x=4, y=20, w=120, h=124)
    const int16_t cardX = 4, cardY = 20, cardW = TFT_W - 8, cardH = 124;
    spr.fillRect(cardX, cardY, cardW, cardH, T.surface);
    spr.drawRect(cardX, cardY, cardW, cardH, T.primary);
    spr.drawRect(cardX + 1, cardY + 1, cardW - 2, cardH - 2, T.dim);

    // Quote Opening Glyph (")
    spr.setTextColor(T.accent);
    spr.setTextSize(2);
    spr.drawString("\"", cardX + 8, cardY + 8);

    // Multi-line Quote Text with Font Size 1 (perfect fit, up to 18 chars/line)
    spr.setTextSize(1);
    spr.setTextColor(T.text);

    const char* q = QUOTES_BANK[_idx];
    char line[32];
    int16_t y = cardY + 28;
    const char* p = q;
    while (*p) {
        const char* nl = strchr(p, '\n');
        size_t len = nl ? nl - p : strlen(p);
        strlcpy(line, p, min(len + 1, (size_t)32u));
        int16_t textW = strlen(line) * 6;
        int16_t x = cardX + (cardW - textW) / 2;
        spr.drawString(line, max((int16_t)(cardX + 10), x), y);
        y += 14;
        if (!nl) break;
        p = nl + 1;
    }

    // Quote Closing Glyph (")
    spr.setTextColor(T.accent);
    spr.setTextSize(2);
    spr.drawString("\"", cardX + cardW - 18, y + 2);

    // Footer Help Row
    spr.setTextColor(T.dim);
    spr.setTextSize(1);
    spr.drawString("< auto (30s)  > next quote", 4, TFT_H - 10);
}

// ══════════════════════════════════════════════════════════════════════════════
// ══════════════════════════════════════════════════════════════════════════════
// AppGPIO
// ══════════════════════════════════════════════════════════════════════════════
static const uint8_t ADC_PINS[]      = { 34, 35, 36, 39 };
static const char*   ADC_NAMES[]     = { "GPIO 34", "GPIO 35", "GPIO 36 (VP)", "GPIO 39 (VN)" };
static const char*   ADC_ROLES[]     = { "ADC1_CH6 (Free)", "ADC1_CH7 (Free)", "ADC1_CH0 (Free)", "ADC1_CH3 (Free)" };

static const uint8_t BUS_PINS[]      = { 21, 22, 18, 23, 25, 26 };
static const char*   BUS_NAMES[]     = { "GPIO 21", "GPIO 22", "GPIO 18", "GPIO 23", "GPIO 25", "GPIO 26" };
static const char*   BUS_ROLES[]     = { "I2C SDA", "I2C SCL", "SPI SCK", "SPI MOSI", "BTN Left", "BTN Right" };

void AppGPIO::onButtonLeft(bool isHold) {
    if (isHold) _mode = (Mode)((_mode + MODE_COUNT - 1) % MODE_COUNT);
    else        _mode = (Mode)((_mode + 1) % MODE_COUNT);
}

void AppGPIO::onButtonRight(bool isLong) {
    if (_mode == ADC_OSCILLOSCOPE) {
        _adcPinIdx = (_adcPinIdx + 1) % 4;
    } else {
        _mode = (Mode)((_mode + 1) % MODE_COUNT);
    }
}

void AppGPIO::renderTFT(TFT_eSprite& spr) {
    const ThemePalette& T = theme();

    if (_mode == ANALOG_PINS) {
        // ── Mode 0: Spacious Analog & Free Pins (GPIO 34, 35, 36, 39) ────────
        DisplayManager::drawHeader("Analog ADC Pins");

        const int16_t cardH  = 26;   // 22px usable + 4px gap = 30px per card; 4 cards = 120px; fits 22..142
        const int16_t cardGap = 4;
        const int16_t startY = 22;

        for (uint8_t i = 0; i < 4; i++) {
            uint8_t pin = ADC_PINS[i];
            int16_t y = startY + i * (cardH + cardGap);

            // Card background
            spr.fillRoundRect(4, y, TFT_W - 8, cardH, 4, T.surface);
            spr.drawRoundRect(4, y, TFT_W - 8, cardH, 4, T.dim);

            // Read live analog voltage
            uint16_t raw = analogRead(pin);
            float volt = (raw / 4095.0f) * 3.3f;

            // Pin Name & Role on top line
            spr.setTextSize(1);
            spr.setTextColor(T.primary);
            spr.drawString(ADC_NAMES[i], 8, y + 3);

            // Voltage Value aligned right
            char vbuf[10]; snprintf(vbuf, sizeof(vbuf), "%.2fV", volt);
            spr.setTextColor(T.accent);
            spr.drawString(vbuf, TFT_W - 12 - strlen(vbuf) * 6, y + 3);

            // Role text (smaller, dimmer)
            spr.setTextColor(T.dim);
            spr.drawString(ADC_ROLES[i], 8, y + 13);

            // Mini voltage bar (right side of role text area is used by ADC val already)
            // Bar: thin, under the whole card
            int16_t barW = TFT_W - 24;
            int16_t fillW = (int16_t)((volt / 3.3f) * barW);
            fillW = constrain(fillW, 0, barW);
            spr.fillRect(8, y + cardH - 5, barW, 3, T.bg);
            if (fillW > 0) {
                uint16_t barCol = (volt > 2.5f) ? T.secondary : ((volt > 1.0f) ? T.primary : T.dim);
                spr.fillRect(8, y + cardH - 5, fillW, 3, barCol);
            }
        }

        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("< mode  > next page", 4, TFT_H - 10);

    } else if (_mode == DIGITAL_BUS) {
        // ── Mode 1: Spacious Digital Bus Logic Monitor ───────────────────────
        DisplayManager::drawHeader("Digital Bus Logic");

        // 6 rows × 20px each = 120px, starting at y=22 → last row bottom = 142, hint at 150 ✓
        const int16_t rowH  = 19;
        const int16_t rowGap = 1;
        const int16_t startY = 22;

        for (uint8_t i = 0; i < 6; i++) {
            uint8_t pin = BUS_PINS[i];
            int16_t y = startY + i * (rowH + rowGap);

            // Card container
            spr.fillRoundRect(4, y, TFT_W - 8, rowH, 3, T.surface);
            spr.drawRoundRect(4, y, TFT_W - 8, rowH, 3, T.dim);

            // Bus Role & Pin label
            spr.setTextSize(1);
            spr.setTextColor(T.text);
            // Compact label: "I2C SDA   P21"
            char lbl[28]; snprintf(lbl, sizeof(lbl), "%-9s P%02d", BUS_ROLES[i], pin);
            spr.drawString(lbl, 6, y + 6);

            // Read live digital state
            bool val = digitalRead(pin);
            uint16_t badgeCol = val ? T.accent : T.dim;

            // Compact HI/LO badge on the right
            spr.fillRoundRect(TFT_W - 32, y + 4, 24, 11, 2, val ? T.accent : T.surface);
            spr.drawRoundRect(TFT_W - 32, y + 4, 24, 11, 2, badgeCol);
            spr.setTextColor(val ? T.bg : T.dim);
            spr.drawString(val ? "HI" : "LO", TFT_W - 29, y + 6);
        }

        spr.setTextColor(T.dim);
        spr.setTextSize(1);
        spr.drawString("< mode  > oscilloscope", 4, TFT_H - 10);

    } else if (_mode == ADC_OSCILLOSCOPE) {
        // ── Mode 2: Precision Voltmeter & Real-Time Waveform Scope ───────────
        uint8_t curPin = ADC_PINS[_adcPinIdx];
        char hdr[32]; snprintf(hdr, sizeof(hdr), "Probe: P%d [ADC1]", curPin);
        DisplayManager::drawHeader(hdr);

        // Read live ADC
        uint16_t raw = analogRead(curPin);
        float volt = (raw / 4095.0f) * 3.3f;

        // Update history buffer
        _adcHistory[_histIdx] = volt;
        _histIdx = (_histIdx + 1) % 64;

        // Big Voltmeter Readout Box (y = 22 .. 54)
        spr.fillRoundRect(4, 20, TFT_W - 8, 34, 4, T.surface);
        spr.drawRoundRect(4, 20, TFT_W - 8, 34, 4, T.primary);

        char vStr[16]; snprintf(vStr, sizeof(vStr), "%.3f", volt);
        spr.setTextSize(3);
        spr.setTextColor(T.primary);
        int16_t tw = strlen(vStr) * 18;
        spr.drawString(vStr, (TFT_W - tw) / 2 - 8, 25);

        spr.setTextSize(2);
        spr.setTextColor(T.secondary);
        spr.drawString("V", (TFT_W + tw) / 2 - 4, 29);

        // Telemetry Stats: Min, Max, Vpp, Raw ADC
        float vMin = 3.3f, vMax = 0.0f;
        for (int i = 0; i < 64; i++) {
            if (_adcHistory[i] < vMin) vMin = _adcHistory[i];
            if (_adcHistory[i] > vMax) vMax = _adcHistory[i];
        }
        float vpp = max(0.0f, vMax - vMin);

        char stats[32]; snprintf(stats, sizeof(stats), "Vpp:%.2fV  ADC:%u", vpp, raw);
        spr.setTextSize(1);
        spr.setTextColor(T.dim);
        spr.drawString(stats, (TFT_W - strlen(stats) * 6) / 2, 44);

        // Real-Time Scope Plot (y = 58 .. 136, h = 78)
        const int16_t gx = 4, gy = 58, gw = TFT_W - 8, gh = 80;
        spr.fillRect(gx, gy, gw, gh, T.bg);
        spr.drawRect(gx, gy, gw, gh, T.secondary);

        // Voltage Grid lines (1V, 2V, 3V)
        for (int v = 1; v <= 3; v++) {
            int16_t lineY = gy + gh - 2 - (int16_t)((v / 3.3f) * (gh - 4));
            spr.drawFastHLine(gx + 2, lineY, gw - 4, T.surface);
            char gv[4]; snprintf(gv, sizeof(gv), "%dV", v);
            spr.setTextColor(T.dim);
            spr.drawString(gv, gx + 3, lineY - 3);
        }

        // Draw continuous waveform
        int16_t prevX = -1, prevY = -1;
        for (int i = 0; i < 60; i++) {
            int sampleIdx = (_histIdx + i) % 64;
            float sampleV = _adcHistory[sampleIdx];
            int16_t px = gx + 2 + i * 2;
            int16_t py = gy + gh - 2 - (int16_t)((sampleV / 3.3f) * (gh - 4));
            if (py < gy + 2) py = gy + 2;
            if (py > gy + gh - 2) py = gy + gh - 2;

            if (prevX >= 0) {
                spr.drawLine(prevX, prevY, px, py, T.primary);
                spr.drawLine(prevX, prevY + 1, px, py + 1, T.accent);
            }
            prevX = px; prevY = py;
        }

        spr.setTextColor(T.dim);
        spr.drawString("< mode  > probe pin", 4, TFT_H - 10);

    } else if (_mode == PINOUT_MAP) {
        // ── Mode 3: Hardware Pinout Reference Map ────────────────────────────
        DisplayManager::drawHeader("ESP32 Pinout Map");

        const int16_t bx = 4, by = 20, bw = TFT_W - 8, bh = 124;
        spr.fillRect(bx, by, bw, bh, T.surface);
        spr.drawRect(bx, by, bw, bh, T.primary);

        spr.setTextSize(1);
        spr.setTextColor(T.accent);
        spr.drawString("HARDWARE PIN MAP:", bx + 6, by + 6);

        spr.setTextColor(T.text);
        spr.drawString("I2C:   SDA=21 SCL=22", bx + 6, by + 20);
        spr.drawString("SPI:   SCK=18 MOSI=23", bx + 6, by + 34);
        spr.drawString("TFT:   CS=15 DC=16 RST=17", bx + 6, by + 48);
        spr.drawString("OLED:  I2C (0x3C)", bx + 6, by + 62);
        spr.drawString("SENS:  DHT=4 BMP=0x76", bx + 6, by + 76);
        spr.drawString("KEYS:  Left=25 Right=26", bx + 6, by + 90);

        spr.drawFastHLine(bx + 4, by + 104, bw - 8, T.dim);
        spr.setTextColor(T.secondary);
        spr.drawString("FREE:  GPIO 34, 35, 36", bx + 6, by + 110);

        spr.setTextColor(T.dim);
        spr.drawString("< mode  > next mode", 4, TFT_H - 10);
    }
}


