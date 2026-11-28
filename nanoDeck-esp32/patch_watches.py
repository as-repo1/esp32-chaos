import sys

# 1. Update AppClock header
with open('src/apps/apps_system.h', 'r') as f:
    content = f.read()

target = '''class AppClock : public AppBase {
    uint8_t _face = 0;
public:'''
replacement = '''class AppClock : public AppBase {
    uint8_t _face = 0;
    int _lastSec = -1;
    uint32_t _lastSecChangeMs = 0;
public:'''
content = content.replace(target, replacement)
with open('src/apps/apps_system.h', 'w') as f:
    f.write(content)

# 2. Update AppClock cpp (Flicker fix + Square face)
with open('src/apps/apps_system.cpp', 'r') as f:
    content = f.read()

target_sec = '''    // High precision fractional seconds for buttery smooth 60 FPS movement
    float subSec = (millis() % 1000) / 1000.0f;
    float smoothSec = ti.tm_sec + subSec;'''
replacement_sec = '''    // High precision fractional seconds for buttery smooth 60 FPS movement
    uint32_t nowMs = millis();
    if (ti.tm_sec != _lastSec) {
        _lastSec = ti.tm_sec;
        _lastSecChangeMs = nowMs;
    }
    float subSec = (nowMs - _lastSecChangeMs) / 1000.0f;
    if (subSec > 1.0f) subSec = 1.0f;
    float smoothSec = ti.tm_sec + subSec;'''
content = content.replace(target_sec, replacement_sec)

target_face = '''    }
}

void AppClock::onButtonRight(bool isHold) {'''
replacement_face = '''    } else if (_face == 3) {
        // ── Face 3: Square Modern (Apple Watch inspired) ─────────────────────
        const int16_t bx = 20, by = 30, bw = 88, bh = 100;
        spr.fillRoundRect(bx, by, bw, bh, 10, T.surface);
        spr.drawRoundRect(bx, by, bw, bh, 10, T.dim);

        // Center time
        char timeBuf[12];
        if (g_cfg.clock12h) {
            uint8_t h12 = (ti.tm_hour % 12 == 0) ? 12 : (ti.tm_hour % 12);
            snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", h12, ti.tm_min);
        } else {
            snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", ti.tm_hour, ti.tm_min);
        }
        spr.setTextSize(3);
        spr.setTextColor(T.primary);
        spr.drawString(timeBuf, bx + 5, by + 16);

        // Seconds and AM/PM
        char secBuf[8]; snprintf(secBuf, sizeof(secBuf), "%02d", ti.tm_sec);
        spr.setTextSize(2);
        spr.setTextColor(T.accent);
        spr.drawString(secBuf, bx + bw - 30, by + 46);
        
        if (g_cfg.clock12h) {
            spr.setTextSize(1);
            spr.setTextColor(T.dim);
            spr.drawString(ti.tm_hour >= 12 ? "PM" : "AM", bx + 10, by + 50);
        }

        // Date and Env on bottom of square
        char dBuf[16]; snprintf(dBuf, sizeof(dBuf), "%02d/%02d", ti.tm_mday, ti.tm_mon + 1);
        spr.setTextSize(1);
        spr.setTextColor(T.secondary);
        spr.drawString(dBuf, bx + 10, by + 76);
        
        char envBuf[16]; snprintf(envBuf, sizeof(envBuf), "%.0fC", g_sensor.temperature);
        spr.setTextColor(T.text);
        spr.drawString(envBuf, bx + bw - 30, by + 76);
        
        // Progress bar along the edge based on seconds
        float pct = subSec; 
        spr.drawFastHLine(bx + 10, by + bh - 10, (bw - 20) * (ti.tm_sec / 60.0f), T.accent);
    }
}

void AppClock::onButtonRight(bool isHold) {'''
content = content.replace(target_face, replacement_face)
content = content.replace('_face = (_face + 1) % 3;', '_face = (_face + 1) % 4;')
content = content.replace('FACE_NAMES[3] = { "Cyber", "Luxury", "Aviator" };', 'FACE_NAMES[4] = { "Cyber", "Luxury", "Aviator", "Square" };')

with open('src/apps/apps_system.cpp', 'w') as f:
    f.write(content)
