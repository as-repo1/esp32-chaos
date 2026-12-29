#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include <math.h>
#include "state.h"

namespace Screensavers {

struct Star3D { float x, y, z; };
static Star3D stars[32];
static bool starsInit = false;

struct Boid { float x, y, vx, vy; };
static Boid boids[22];
static bool boidsInit = false;
static unsigned long rippleUntilMs = 0;

struct RainCol { float y; float speed; uint8_t len; char ch; };
static RainCol rain[21];
static bool rainInit = false;

inline void getBurnShift(int& ox, int& oy) {
  uint32_t slot = (millis() / (BURN_IN_SHIFT_SEC * 1000UL)) % 9;
  const int8_t dx[9] = {0, 1, 1, 0, -1, -1, -1, 0, 1};
  const int8_t dy[9] = {0, 0, 1, 1, 1, 0, -1, -1, -1};
  ox = dx[slot];
  oy = dy[slot];
}

// --------------------------------------------------------------------
// 1. State-Reactive Cyber-Cat / Bongo Buddy
// --------------------------------------------------------------------
inline void drawHeart(U8G2* g, int x, int y) {
  g->drawPixel(x + 1, y); g->drawPixel(x + 3, y);
  g->drawHLine(x, y + 1, 5);
  g->drawHLine(x, y + 2, 5);
  g->drawHLine(x + 1, y + 3, 3);
  g->drawPixel(x + 2, y + 4);
}

inline void renderCyberCat(U8G2* g, int ox, int oy) {
  unsigned long now = millis();
  bool playing = (mediaState.status == 1) || (mediaState.energy > 12);
  bool hot = (sysTel.cpuTemp >= 80 || sysTel.gpuTemp >= 80);
  bool petted = (now - hudState.lastPetMs) < 2600;
  bool sleepy = (!playing && !petted && !hot && (now - hudState.lastInputMs > 180000));

  float phase = now * (playing ? (0.012f + mediaState.energy * 0.00025f) : 0.004f);
  int bounce = playing ? (int)(fabsf(sinf(phase)) * (2.0f + mediaState.energy * 0.03f)) : 0;
  int cx = 64 + ox;
  int cy = 34 + oy - bounce;

  // Desk edge
  g->drawLine(14 + ox, 52 + oy, 114 + ox, 52 + oy);
  g->drawLine(10 + ox, 55 + oy, 118 + ox, 55 + oy);

  // Mini laptop / monitor corner on desk
  g->drawRFrame(18 + ox, 39 + oy, 18, 13, 2);
  g->drawHLine(16 + ox, 52 + oy, 22);
  g->drawHLine(21 + ox, 43 + oy, 8);
  g->drawHLine(21 + ox, 46 + oy, 11);

  // Cat body & rounded head
  g->drawCircle(cx, cy, 14, U8G2_DRAW_ALL);
  // Erase bottom of circle behind desk
  g->setDrawColor(0);
  g->drawBox(cx - 16, 48 + oy, 32, 8);
  g->setDrawColor(1);

  // Cat Ears (twitch occasionally)
  int earTwitch = ((now / 3200) % 7 == 0 && (now % 3200) < 180) ? 1 : 0;
  g->drawTriangle(cx - 13, cy - 6, cx - 15, cy - 20 + earTwitch, cx - 4, cy - 12);
  g->drawTriangle(cx + 13, cy - 6, cx + 15, cy - 20, cx + 4, cy - 12);

  // Headphones if music playing!
  if (playing) {
    g->drawArc(cx, cy - 2, 16, 0, 128);
    g->drawRBox(cx - 18, cy - 6, 5, 10, 2);
    g->drawRBox(cx + 14, cy - 6, 5, 10, 2);
  }

  // Eyes & Mouth
  bool blink = ((now % 3700) < 140);
  if (petted) {
    // Happy ^ ^ eyes
    g->drawLine(cx - 8, cy - 2, cx - 5, cy - 5);
    g->drawLine(cx - 5, cy - 5, cx - 2, cy - 2);
    g->drawLine(cx + 2, cy - 2, cx + 5, cy - 5);
    g->drawLine(cx + 5, cy - 5, cx + 8, cy - 2);
  } else if (sleepy || blink) {
    g->drawHLine(cx - 8, cy - 2, 5);
    g->drawHLine(cx + 3, cy - 2, 5);
  } else {
    g->drawDisc(cx - 5, cy - 3, 2);
    g->drawDisc(cx + 5, cy - 3, 2);
    // Eye sparkle
    g->setDrawColor(0);
    g->drawPixel(cx - 6, cy - 4);
    g->drawPixel(cx + 4, cy - 4);
    g->setDrawColor(1);
  }

  // Cute ":3" mouth + whiskers
  g->drawPixel(cx, cy + 1);
  g->drawLine(cx - 3, cy + 3, cx, cy + 2);
  g->drawLine(cx, cy + 2, cx + 3, cy + 3);
  g->drawHLine(cx - 19, cy, 5);
  g->drawHLine(cx - 18, cy + 3, 4);
  g->drawHLine(cx + 14, cy, 5);
  g->drawHLine(cx + 14, cy + 3, 4);

  // Bongo paws tapping desk!
  bool leftDown = playing ? (((int)(phase * 2.0f) % 2) == 0) : false;
  bool rightDown = playing ? !leftDown : false;
  int lPawY = leftDown ? (49 + oy) : (43 + oy);
  int rPawY = rightDown ? (49 + oy) : (43 + oy);
  g->drawRBox(cx - 14, lPawY, 7, 5, 2);
  g->drawRBox(cx + 7, rPawY, 7, 5, 2);
  if (leftDown) g->drawHLine(cx - 16, 51 + oy, 11);
  if (rightDown) g->drawHLine(cx + 5, 51 + oy, 11);

  // State overlays: Hearts, Sweat, or Zzz
  if (petted) {
    int floatY = (int)((now - hudState.lastPetMs) / 70) % 18;
    drawHeart(g, cx - 22, 26 - floatY);
    drawHeart(g, cx + 17, 20 - (floatY / 2));
  } else if (hot) {
    int dropY = (now / 80) % 10;
    g->drawTriangle(cx + 16, cy - 12 + dropY, cx + 14, cy - 7 + dropY, cx + 18, cy - 7 + dropY);
  } else if (sleepy) {
    g->setFont(u8g2_font_5x7_tr);
    int zOff = (now / 350) % 6;
    g->drawStr(cx + 17, cy - 10 - zOff, "z");
    g->drawStr(cx + 23, cy - 16 - zOff, "Z");
  }

  // Subtle clock + mini audio bars at bottom
  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(4 + ox, 63 + oy, sysTel.clockStr.c_str());
  for (int i = 0; i < 8; i++) {
    int h = (int)(mediaState.smoothBands[i * 2] * 0.08f);
    if (h > 0) g->drawBox(88 + ox + i * 4, 63 + oy - h, 2, h);
  }
}

// --------------------------------------------------------------------
// 2. 3D Rotating Wireframe Polyhedron + Parallax Starfield
// --------------------------------------------------------------------
inline void render3DPoly(U8G2* g, int ox, int oy) {
  if (!starsInit) {
    for (auto& s : stars) {
      s.x = random(-100, 100);
      s.y = random(-100, 100);
      s.z = random(10, 100);
    }
    starsInit = true;
  }

  // Starfield
  float starSpeed = 0.7f + mediaState.energy * 0.04f;
  for (auto& s : stars) {
    s.z -= starSpeed;
    if (s.z <= 1.0f) {
      s.x = random(-100, 100);
      s.y = random(-100, 100);
      s.z = 100.0f;
    }
    int sx = 64 + ox + (int)(s.x * 48.0f / s.z);
    int sy = 32 + oy + (int)(s.y * 48.0f / s.z);
    if (sx >= 0 && sx < 128 && sy >= 0 && sy < 64) {
      g->drawPixel(sx, sy);
      if (s.z < 35.0f) g->drawPixel(sx + 1, sy);
    }
  }

  // 3D Cube + Inner Octahedron pulsing with audio energy
  float t = millis() * 0.0014f;
  float ax = t * 0.9f;
  float ay = t * 1.3f;
  float az = t * 0.5f;
  float scale = 15.0f + mediaState.energy * 0.09f;

  auto project = [&](float vx, float vy, float vz, int& px, int& py) {
    // Rotate X
    float y1 = vy * cosf(ax) - vz * sinf(ax);
    float z1 = vy * sinf(ax) + vz * cosf(ax);
    // Rotate Y
    float x2 = vx * cosf(ay) + z1 * sinf(ay);
    float z2 = -vx * sinf(ay) + z1 * cosf(ay);
    // Rotate Z
    float x3 = x2 * cosf(az) - y1 * sinf(az);
    float y3 = x2 * sinf(az) + y1 * cosf(az);

    float dist = 3.2f + z2;
    px = 64 + ox + (int)((x3 * scale * 2.2f) / dist);
    py = 32 + oy + (int)((y3 * scale * 2.2f) / dist);
  };

  const float cv[8][3] = {
    {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
    {-1,-1, 1},{1,-1, 1},{1,1, 1},{-1,1, 1}
  };
  const uint8_t ce[12][2] = {
    {0,1},{1,2},{2,3},{3,0},
    {4,5},{5,6},{6,7},{7,4},
    {0,4},{1,5},{2,6},{3,7}
  };
  int cx[8], cy[8];
  for (int i = 0; i < 8; i++) project(cv[i][0], cv[i][1], cv[i][2], cx[i], cy[i]);
  for (int i = 0; i < 12; i++) {
    g->drawLine(cx[ce[i][0]], cy[ce[i][0]], cx[ce[i][1]], cy[ce[i][1]]);
  }

  // Inner Octahedron counter-scale
  float is = 0.72f;
  const float ov[6][3] = {
    {0,-is,0},{0,is,0},{-is,0,0},{is,0,0},{0,0,-is},{0,0,is}
  };
  const uint8_t oe[12][2] = {
    {0,2},{0,3},{0,4},{0,5},
    {1,2},{1,3},{1,4},{1,5},
    {2,4},{4,3},{3,5},{5,2}
  };
  int px[6], py[6];
  for (int i = 0; i < 6; i++) project(ov[i][0], ov[i][1], ov[i][2], px[i], py[i]);
  for (int i = 0; i < 12; i++) {
    g->drawLine(px[oe[i][0]], py[oe[i][0]], px[oe[i][1]], py[oe[i][1]]);
  }

  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(3 + ox, 62 + oy, sysTel.clockStr.c_str());
}

// --------------------------------------------------------------------
// 3. Synthwave Horizon Grid + Retro Sun + Reactive Mountains
// --------------------------------------------------------------------
inline void renderSynthwave(U8G2* g, int ox, int oy) {
  int hy = 34 + oy; // Horizon Y

  // Retro striped sun
  int sunX = 64 + ox;
  int sunY = hy - 4;
  g->drawCircle(sunX, sunY, 17, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  for (int y = sunY - 16; y < hy; y += 3) {
    int dy = sunY - y;
    if (dy >= 0 && dy <= 17) {
      int hw = (int)sqrtf(17.0f * 17.0f - dy * dy);
      if (y % 6 != 0) g->drawHLine(sunX - hw, y, hw * 2);
    }
  }

  // Audio-reactive mountain skyline along horizon
  int prevX = ox;
  int prevY = hy;
  for (int i = 0; i < SPEC_BANDS; i++) {
    int mx = ox + (i * 128) / (SPEC_BANDS - 1);
    float val = mediaState.smoothBands[i];
    if (val < 2.0f) val = (sinf(i * 0.9f + millis() * 0.001f) + 1.0f) * 3.5f;
    int my = hy - (int)(val * 0.22f);
    if (i > 0) g->drawLine(prevX, prevY, mx, my);
    prevX = mx;
    prevY = my;
  }

  // Clear below horizon and draw perspective grid
  g->setDrawColor(0);
  g->drawBox(0, hy, 128, 64 - hy);
  g->setDrawColor(1);
  g->drawHLine(0, hy, 128);

  // Converging radial grid lines
  for (int i = -6; i <= 6; i++) {
    int xTop = 64 + ox + i * 10;
    int xBot = 64 + ox + i * 32;
    g->drawLine(xTop, hy, xBot, 63);
  }

  // Scrolling horizontal perspective lines
  float scroll = fmodf(millis() * (0.0018f + mediaState.energy * 0.00004f), 1.0f);
  for (int i = 0; i < 6; i++) {
    float z = (i + scroll) / 6.0f;
    int y = hy + (int)(powf(z, 1.85f) * (63 - hy));
    if (y >= hy && y < 64) g->drawHLine(0, y, 128);
  }

  // Tiny clock badge top-left
  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(3 + ox, 8 + oy, sysTel.clockStr.c_str());
}

// --------------------------------------------------------------------
// 4. Interactive Particle Boids (Touch creates burst + ripple)
// --------------------------------------------------------------------
inline void renderBoids(U8G2* g, int ox, int oy) {
  if (!boidsInit) {
    for (auto& b : boids) {
      b.x = random(10, 118);
      b.y = random(10, 54);
      b.vx = random(-20, 20) * 0.08f;
      b.vy = random(-20, 20) * 0.08f;
    }
    boidsInit = true;
  }

  unsigned long now = millis();
  if (now - hudState.lastPetMs < 120) {
    rippleUntilMs = now + 900;
    for (auto& b : boids) {
      float dx = b.x - 64.0f, dy = b.y - 32.0f;
      float d = sqrtf(dx * dx + dy * dy) + 1.0f;
      b.vx += (dx / d) * 1.6f;
      b.vy += (dy / d) * 1.6f;
    }
  }

  // Orbiting attractor
  float t = now * 0.0016f;
  float ax = 64.0f + cosf(t) * 34.0f;
  float ay = 32.0f + sinf(t * 1.4f) * 18.0f;

  for (int i = 0; i < 22; i++) {
    auto& b = boids[i];
    // Pull gently toward attractor
    b.vx += (ax - b.x) * 0.0035f;
    b.vy += (ay - b.y) * 0.0035f;

    // Separation from neighbors
    for (int j = 0; j < 22; j++) {
      if (i == j) continue;
      float dx = b.x - boids[j].x;
      float dy = b.y - boids[j].y;
      float d2 = dx * dx + dy * dy;
      if (d2 > 0.1f && d2 < 49.0f) {
        b.vx += dx * 0.015f;
        b.vy += dy * 0.015f;
      }
    }

    // Clamp velocity
    float speed = sqrtf(b.vx * b.vx + b.vy * b.vy);
    float maxSpd = 1.9f + mediaState.energy * 0.02f;
    if (speed > maxSpd) {
      b.vx = (b.vx / speed) * maxSpd;
      b.vy = (b.vy / speed) * maxSpd;
    }
    b.x += b.vx;
    b.y += b.vy;
    if (b.x < 2) b.x = 125; if (b.x > 125) b.x = 2;
    if (b.y < 2) b.y = 61;  if (b.y > 61)  b.y = 2;

    int x1 = (int)b.x + ox, y1 = (int)b.y + oy;
    int x0 = (int)(b.x - b.vx * 2.2f) + ox, y0 = (int)(b.y - b.vy * 2.2f) + oy;
    g->drawLine(x0, y0, x1, y1);
    g->drawDisc(x1, y1, 1);
  }

  if (now < rippleUntilMs) {
    int r = (int)((900 - (rippleUntilMs - now)) * 0.05f);
    g->drawCircle(64 + ox, 32 + oy, r);
  }

  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(3 + ox, 8 + oy, sysTel.clockStr.c_str());
}

// --------------------------------------------------------------------
// 5. Minimalist Big Clock + Live Audio Spectrum Horizon
// --------------------------------------------------------------------
inline void renderMorphClock(U8G2* g, int ox, int oy) {
  g->setFont(u8g2_font_logisoso24_tn);
  int w = g->getStrWidth(sysTel.clockStr.c_str());
  g->drawStr((128 - w) / 2 + ox, 34 + oy, sysTel.clockStr.c_str());

  g->setFont(u8g2_font_6x10_tr);
  String sub = sysTel.dateStr;
  if (sysTel.hasWeather) {
    sub += "  " + String(sysTel.weatherTemp) + "C";
  }
  int sw = g->getStrWidth(sub.c_str());
  g->drawStr((128 - sw) / 2 + ox, 45 + oy, sub.c_str());

  // Whisper-quiet 16-band spectrum along bottom
  for (int i = 0; i < SPEC_BANDS; i++) {
    int h = (int)(mediaState.smoothBands[i] * 0.16f);
    int bx = 4 + ox + i * 7 + (i / 2);
    if (h > 0) g->drawBox(bx, 63 + oy - h, 5, h);
    else g->drawHLine(bx, 62 + oy, 5);
  }
}

// --------------------------------------------------------------------
// 6. Matrix Digital Rain + Notification Glitch
// --------------------------------------------------------------------
inline void renderMatrixRain(U8G2* g, int ox, int oy) {
  if (!rainInit) {
    for (int i = 0; i < 21; i++) {
      rain[i].y = random(-40, 64);
      rain[i].speed = 0.7f + random(0, 16) * 0.12f;
      rain[i].len = random(4, 9);
      rain[i].ch = (char)random(33, 125);
    }
    rainInit = true;
  }

  g->setFont(u8g2_font_5x7_tr);
  bool glitch = hudState.toastActive && ((millis() / 90) % 2 == 0);

  for (int i = 0; i < 21; i++) {
    rain[i].y += rain[i].speed;
    if (rain[i].y - rain[i].len * 7 > 64) {
      rain[i].y = -random(2, 18);
      rain[i].speed = 0.7f + random(0, 16) * 0.12f;
    }
    int x = 2 + ox + i * 6 + (glitch && (i % 3 == 0) ? random(-4, 5) : 0);
    for (int k = 0; k < rain[i].len; k++) {
      int cy = (int)rain[i].y - k * 7 + oy;
      if (cy >= 0 && cy < 70) {
        char buf[2] = { (char)(33 + ((rain[i].ch + i * 7 + k * 13 + (int)(rain[i].y / 5)) % 90)), '\0' };
        if (k == 0) {
          g->drawBox(x - 1, cy - 6, 6, 7);
          g->setDrawColor(0);
          g->drawStr(x, cy, buf);
          g->setDrawColor(1);
        } else {
          g->drawStr(x, cy, buf);
        }
      }
    }
  }

  // Inverted clock pill in center-bottom
  int cw = g->getStrWidth(sysTel.clockStr.c_str());
  int cx = (128 - cw) / 2 - 3 + ox;
  g->setDrawColor(0);
  g->drawBox(cx, 53 + oy, cw + 6, 10);
  g->setDrawColor(1);
  g->drawFrame(cx, 53 + oy, cw + 6, 10);
  g->drawStr(cx + 3, 61 + oy, sysTel.clockStr.c_str());
}

inline void render(U8G2* g) {
  int ox = 0, oy = 0;
  getBurnShift(ox, oy);

  switch (hudState.saverMode) {
    case SAVER_CYBER_CAT:   renderCyberCat(g, ox, oy); break;
    case SAVER_3D_POLY:     render3DPoly(g, ox, oy); break;
    case SAVER_SYNTHWAVE:   renderSynthwave(g, ox, oy); break;
    case SAVER_LIFE_BOIDS:  renderBoids(g, ox, oy); break;
    case SAVER_MORPH_CLOCK: renderMorphClock(g, ox, oy); break;
    case SAVER_MATRIX_RAIN: renderMatrixRain(g, ox, oy); break;
    default:                renderCyberCat(g, ox, oy); break;
  }
}

} // namespace Screensavers
