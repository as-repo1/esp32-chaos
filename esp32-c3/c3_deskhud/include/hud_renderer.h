#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include <math.h>
#include "state.h"
#include "screensavers.h"

namespace HudRenderer {

inline void updateSpectrumPhysics() {
  unsigned long now = millis();
  bool stale = (now - mediaState.lastSpectrumMs) > 650;
  for (size_t i = 0; i < SPEC_BANDS; i++) {
    float target = stale ? 0.0f : (float)mediaState.bands[i];
    // Fast attack, smooth decay
    if (target > mediaState.smoothBands[i]) {
      mediaState.smoothBands[i] += (target - mediaState.smoothBands[i]) * 0.65f;
    } else {
      mediaState.smoothBands[i] *= 0.80f;
    }
    if (mediaState.smoothBands[i] > mediaState.peakBands[i]) {
      mediaState.peakBands[i] = mediaState.smoothBands[i];
    } else {
      mediaState.peakBands[i] = max(0.0f, mediaState.peakBands[i] - 1.4f);
    }
  }
  if (stale) mediaState.energy = (uint8_t)(mediaState.energy * 0.85f);
}

inline void drawMarqueeText(U8G2* g, int x, int y, int maxW, const String& txt) {
  int w = g->getStrWidth(txt.c_str());
  if (w <= maxW) {
    g->drawStr(x, y, txt.c_str());
    return;
  }
  // Smooth ping-pong or wrap scroll
  int overflow = w - maxW + 14;
  int periodMs = 4500 + overflow * 35;
  int phase = (millis() % periodMs);
  int offset = 0;
  if (phase > 1200) {
    int scrollPhase = phase - 1200;
    int maxScrollMs = periodMs - 2000;
    if (scrollPhase < maxScrollMs && maxScrollMs > 0) {
      offset = (scrollPhase * overflow) / maxScrollMs;
    } else {
      offset = overflow;
    }
  }
  g->setClipWindow(x, y - 11, x + maxW, y + 3);
  g->drawStr(x - offset, y, txt.c_str());
  g->setMaxClipWindow();
}

inline void drawProgressBar(U8G2* g, int x, int y, int w, int h, uint8_t pct) {
  pct = min<uint8_t>(pct, 100);
  g->drawFrame(x, y, w, h);
  int fillW = ((w - 2) * pct) / 100;
  if (fillW > 0) g->drawBox(x + 1, y + 1, fillW, h - 2);
}

inline void drawSparkline(U8G2* g, int x, int y, int w, int h, const uint8_t* hist, uint8_t head) {
  g->drawFrame(x, y, w, h);
  int innerW = w - 2;
  int innerH = h - 3;
  int prevPx = -1, prevPy = -1;
  for (int i = 0; i < SPARK_LEN; i++) {
    uint8_t v = hist[(head + i) % SPARK_LEN];
    int px = x + 1 + (i * (innerW - 1)) / (SPARK_LEN - 1);
    int py = y + h - 2 - ((v * innerH) / 100);
    if (prevPx >= 0) g->drawLine(prevPx, prevPy, px, py);
    prevPx = px;
    prevPy = py;
  }
}

inline String fmtSpeed(float kbps) {
  char buf[12];
  if (kbps >= 1024.0f) snprintf(buf, sizeof(buf), "%.1fM", kbps / 1024.0f);
  else snprintf(buf, sizeof(buf), "%.0fK", kbps);
  return String(buf);
}

inline String fmtTimeMMSS(int32_t sec) {
  if (sec < 0) sec = 0;
  char buf[10];
  snprintf(buf, sizeof(buf), "%02ld:%02ld", (long)(sec / 60), (long)(sec % 60));
  return String(buf);
}

// --------------------------------------------------------------------
// Top Chrome Status Bar (y = 0..10) & Bottom Dots (y = 60..63)
// --------------------------------------------------------------------
inline void drawStatusBar(U8G2* g) {
  static const char* pageNames[PAGE_COUNT] = {
    "MEDIA", "VITALS", "NET", "NOTIF", "FOCUS", "EXEC", "CLOCK"
  };

  g->setFont(u8g2_font_5x7_tr);
  // Active page pill
  const char* pname = pageNames[hudState.currentPage];
  int pw = g->getStrWidth(pname) + 6;
  g->drawRBox(0, 0, pw, 9, 2);
  g->setDrawColor(0);
  g->drawStr(3, 7, pname);
  g->setDrawColor(1);

  // Right side indicators: Clock, Unread Bell, Mic Mute, Link
  int rx = 127;

  // Clock on far right
  int cw = g->getStrWidth(sysTel.clockStr.c_str());
  rx -= cw;
  g->drawStr(rx, 7, sysTel.clockStr.c_str());
  rx -= 4;

  // Link status badge (W = WiFi, U = USB, ! = offline)
  bool pcAlive = (millis() - hudState.lastPcRxMs) < 6000;
  const char* linkCh = hudState.wifiConnected ? (pcAlive ? "W" : "w") : (pcAlive ? "U" : "!");
  rx -= 7;
  g->drawFrame(rx, 0, 7, 9);
  g->drawStr(rx + 1, 7, linkCh);
  rx -= 3;

  // Mic Mute pill
  if (mediaState.micMuted) {
    rx -= 15;
    g->drawBox(rx, 0, 14, 9);
    g->setDrawColor(0);
    g->drawStr(rx + 2, 7, "M!");
    g->setDrawColor(1);
    rx -= 3;
  }

  // Unread notifications badge
  if (hudState.unreadCount > 0) {
    char nb[6];
    snprintf(nb, sizeof(nb), "*%u", hudState.unreadCount);
    int nw = g->getStrWidth(nb) + 2;
    rx -= nw;
    g->drawStr(rx, 7, nb);
  }

  g->drawHLine(0, 10, 128);
}

inline void drawPageDots(U8G2* g) {
  int totalW = PAGE_COUNT * 7 + 4;
  int startX = (128 - totalW) / 2;
  for (int i = 0; i < PAGE_COUNT; i++) {
    int x = startX + i * 7 + (i > (int)hudState.currentPage ? 4 : 0);
    if (i == (int)hudState.currentPage) {
      g->drawBox(x, 61, 8, 2);
    } else {
      g->drawPixel(x + 1, 62);
    }
  }
}

// --------------------------------------------------------------------
// Page 0: Now Playing + Real-Time 16-Band Spectrum
// --------------------------------------------------------------------
inline void renderPageMedia(U8G2* g, int xOff) {
  // Animated vinyl disc icon on left (x=10, y=21)
  int vx = 10 + xOff, vy = 22;
  g->drawCircle(vx, vy, 8);
  g->drawCircle(vx, vy, 2);
  if (mediaState.status == 1) {
    float a = millis() * 0.006f;
    g->drawLine(vx, vy, vx + (int)(cosf(a) * 6), vy + (int)(sinf(a) * 6));
    g->drawLine(vx, vy, vx - (int)(cosf(a) * 6), vy - (int)(sinf(a) * 6));
  } else {
    // Pause bars inside vinyl
    g->drawBox(vx - 3, vy - 3, 2, 6);
    g->drawBox(vx + 1, vy - 3, 2, 6);
  }

  // Title & Artist
  g->setFont(u8g2_font_6x10_tr);
  drawMarqueeText(g, 22 + xOff, 21, 104, mediaState.title);
  g->setFont(u8g2_font_5x7_tr);
  drawMarqueeText(g, 22 + xOff, 30, 80, mediaState.artist);

  // Volume pill top-right of media area
  char vbuf[8];
  snprintf(vbuf, sizeof(vbuf), "V%u", mediaState.volume);
  g->drawStr(106 + xOff, 30, vbuf);

  // Track progress bar
  uint8_t prog = 0;
  if (mediaState.durSec > 0) {
    prog = (uint8_t)min<uint32_t>(100, (mediaState.posSec * 100UL) / mediaState.durSec);
  }
  drawProgressBar(g, 2 + xOff, 34, 124, 4, prog);

  // 16-band spectrum analyzer (y = 40..58)
  for (int i = 0; i < SPEC_BANDS; i++) {
    int bx = 2 + xOff + i * 8;
    int h = (int)(mediaState.smoothBands[i] * 0.17f);
    int py = 58 - (int)(mediaState.peakBands[i] * 0.17f);
    if (h > 0) g->drawBox(bx, 58 - h, 6, h);
    else g->drawHLine(bx, 57, 6);
    if (py < 57 && py >= 40) g->drawHLine(bx, py, 6);
  }
}

// --------------------------------------------------------------------
// Page 1: System Vitals (CPU, GPU, RAM, / and /home) + Deep View
// --------------------------------------------------------------------
inline void renderPageVitals(U8G2* g, int xOff) {
  g->setFont(u8g2_font_5x7_tr);
  if (!hudState.vitalsDeepView) {
    // Left column (x=0..61): CPU% + Sparkline + RAM bar
    char buf[24];
    snprintf(buf, sizeof(buf), "CPU %u%% %uC", sysTel.cpuPct, sysTel.cpuTemp);
    g->drawStr(1 + xOff, 19, buf);
    drawSparkline(g, 1 + xOff, 21, 60, 22, sysTel.cpuHist, sysTel.histIdx);

    snprintf(buf, sizeof(buf), "RAM %.1f/%.0fG", sysTel.ramUsedGb, sysTel.ramTotalGb);
    g->drawStr(1 + xOff, 51, buf);
    drawProgressBar(g, 1 + xOff, 53, 60, 5, sysTel.ramPct);

    // Divider
    g->drawVLine(63 + xOff, 13, 45);

    // Right column (x=66..127): GPU + / + /home
    snprintf(buf, sizeof(buf), "GPU %u%% %uC", sysTel.gpuPct, sysTel.gpuTemp);
    g->drawStr(66 + xOff, 19, buf);
    drawProgressBar(g, 66 + xOff, 21, 61, 5, sysTel.gpuPct);

    snprintf(buf, sizeof(buf), "/     %u%%", sysTel.rootPct);
    g->drawStr(66 + xOff, 35, buf);
    drawProgressBar(g, 66 + xOff, 37, 61, 5, sysTel.rootPct);

    snprintf(buf, sizeof(buf), "/home %u%%", sysTel.homePct);
    g->drawStr(66 + xOff, 51, buf);
    drawProgressBar(g, 66 + xOff, 53, 61, 5, sysTel.homePct);
  } else {
    // Deep View: Free disk space + Top 3 processes
    char buf[32];
    snprintf(buf, sizeof(buf), "/:%u/%uG  ~:%u/%uG",
             sysTel.rootFreeGb, sysTel.rootTotalGb,
             sysTel.homeFreeGb, sysTel.homeTotalGb);
    g->drawStr(1 + xOff, 19, buf);
    g->drawHLine(0 + xOff, 21, 128);

    g->drawStr(1 + xOff, 29, "TOP PROCESSES:");
    for (int i = 0; i < 3; i++) {
      drawMarqueeText(g, 2 + xOff, 38 + i * 8, 124, sysTel.topProcs[i]);
    }
  }
}

// --------------------------------------------------------------------
// Page 2: Network Throughput & VPN Status
// --------------------------------------------------------------------
inline void renderPageNetwork(U8G2* g, int xOff) {
  g->setFont(u8g2_font_5x7_tr);
  String dn = "DN " + fmtSpeed(sysTel.rxKbps);
  String up = "UP " + fmtSpeed(sysTel.txKbps);

  g->drawStr(1 + xOff, 19, dn.c_str());
  drawSparkline(g, 1 + xOff, 21, 62, 22, sysTel.rxHist, sysTel.histIdx);

  g->drawStr(66 + xOff, 19, up.c_str());
  drawSparkline(g, 66 + xOff, 21, 61, 22, sysTel.txHist, sysTel.histIdx);

  char line1[32];
  snprintf(line1, sizeof(line1), "IP:%s", sysTel.pcIp.c_str());
  g->drawStr(1 + xOff, 51, line1);

  if (sysTel.vpnActive) {
    g->drawRBox(96 + xOff, 44, 30, 8, 2);
    g->setDrawColor(0);
    g->drawStr(100 + xOff, 51, "VPN");
    g->setDrawColor(1);
  } else {
    g->drawFrame(96 + xOff, 44, 30, 8);
    g->drawStr(98 + xOff, 51, "NOVPN");
  }

  char line2[32];
  snprintf(line2, sizeof(line2), "PING:%ums  SSID:%s", sysTel.pingMs, sysTel.wifiSsid.c_str());
  drawMarqueeText(g, 1 + xOff, 59, 126, String(line2));
}

// --------------------------------------------------------------------
// Page 3: Notification Center
// --------------------------------------------------------------------
inline void renderPageNotifs(U8G2* g, int xOff) {
  g->setFont(u8g2_font_5x7_tr);
  if (hudState.notifCount == 0) {
    g->drawCircle(64 + xOff, 28, 7);
    g->drawStr(28 + xOff, 46, "All caught up!");
    g->drawStr(22 + xOff, 56, "No PC notifications");
    return;
  }

  uint8_t idx = hudState.notifCursor % hudState.notifCount;
  const NotificationItem& n = hudState.notifs[idx];

  // Header: [App]  1/4  03:40
  char hdr[24];
  snprintf(hdr, sizeof(hdr), "[%s]", n.app.c_str());
  drawMarqueeText(g, 1 + xOff, 19, 76, String(hdr));

  char meta[16];
  snprintf(meta, sizeof(meta), "%u/%u %s", idx + 1, hudState.notifCount, n.ts.c_str());
  int mw = g->getStrWidth(meta);
  g->drawStr(127 - mw + xOff, 19, meta);
  g->drawHLine(0 + xOff, 21, 128);

  // Title + Body (simple 2-line wrap)
  g->setFont(u8g2_font_6x10_tr);
  drawMarqueeText(g, 1 + xOff, 31, 126, n.title);

  g->setFont(u8g2_font_5x7_tr);
  String b1 = n.body.substring(0, 25);
  String b2 = n.body.length() > 25 ? n.body.substring(25, 50) : "";
  g->drawStr(1 + xOff, 41, b1.c_str());
  if (b2.length()) g->drawStr(1 + xOff, 49, b2.c_str());

  g->drawStr(1 + xOff, 58, "1x:Dismiss   2x:Next");
}

// --------------------------------------------------------------------
// Page 4: Pomodoro / Focus Timer
// --------------------------------------------------------------------
inline void renderPagePomodoro(U8G2* g, int xOff) {
  int cx = 24 + xOff, cy = 35, r = 18;
  g->drawCircle(cx, cy, r);
  g->drawCircle(cx, cy, r - 3);

  int32_t totalSec = (pomoState.isBreak ? pomoState.breakMin : pomoState.workMin) * 60;
  float frac = totalSec > 0 ? (float)pomoState.remainSec / (float)totalSec : 0.0f;
  // Draw sweeping radial hand + animated pulse dot when running
  float ang = -1.5708f + (1.0f - frac) * 6.28318f;
  g->drawLine(cx, cy, cx + (int)(cosf(ang) * (r - 4)), cy + (int)(sinf(ang) * (r - 4)));
  if (pomoState.running && ((millis() / 500) % 2 == 0)) {
    g->drawDisc(cx, cy, 3);
  }

  g->setFont(u8g2_font_logisoso18_tn);
  String tstr = fmtTimeMMSS(pomoState.remainSec);
  g->drawStr(50 + xOff, 37, tstr.c_str());

  g->setFont(u8g2_font_5x7_tr);
  char status[24];
  snprintf(status, sizeof(status), "%s | Done:%u",
           pomoState.isBreak ? "BREAK" : (pomoState.running ? "FOCUSING" : "READY"),
           pomoState.completed);
  g->drawStr(50 + xOff, 48, status);
  g->drawStr(50 + xOff, 58, "1x:Run  2x:Mode");
}

// --------------------------------------------------------------------
// Page 5: Quick PC Action Launcher
// --------------------------------------------------------------------
inline void renderPageActions(U8G2* g, int xOff) {
  static const char* labels[ACT_COUNT] = {
    "Toggle Mic Mute",
    "Switch Audio Output",
    "Media Play / Pause",
    "Lock PC Screen",
    "Take Screenshot",
    "Run Custom Script"
  };

  g->setFont(u8g2_font_6x10_tr);
  int start = max(0, (int)hudState.actionCursor - 1);
  if (start > (int)ACT_COUNT - 3) start = (int)ACT_COUNT - 3;

  for (int row = 0; row < 3; row++) {
    int idx = start + row;
    int y = 14 + row * 13;
    if (idx == (int)hudState.actionCursor) {
      g->drawRBox(1 + xOff, y, 126, 12, 2);
      g->setDrawColor(0);
      g->drawStr(6 + xOff, y + 9, ">");
      g->drawStr(15 + xOff, y + 9, labels[idx]);
      g->setDrawColor(1);
    } else {
      g->drawStr(15 + xOff, y + 9, labels[idx]);
    }
  }
  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(2 + xOff, 59, "1x:Execute   2x:Next");
}

// --------------------------------------------------------------------
// Page 6: Clock, Weather & Next Alert
// --------------------------------------------------------------------
inline void drawWeatherIcon(U8G2* g, int x, int y, uint8_t code) {
  if (code == 0) {
    // Sun
    g->drawCircle(x + 8, y + 8, 4);
    for (int i = 0; i < 8; i++) {
      float a = i * 0.7854f;
      g->drawLine(x + 8 + (int)(cosf(a) * 6), y + 8 + (int)(sinf(a) * 6),
                  x + 8 + (int)(cosf(a) * 8), y + 8 + (int)(sinf(a) * 8));
    }
  } else if (code == 2 || code == 3) {
    // Cloud + rain/storm
    g->drawCircle(x + 6, y + 7, 4);
    g->drawCircle(x + 11, y + 6, 5);
    g->drawBox(x + 4, y + 8, 11, 4);
    g->drawLine(x + 5, y + 14, x + 4, y + 17);
    g->drawLine(x + 9, y + 14, x + 8, y + 17);
    g->drawLine(x + 13, y + 14, x + 12, y + 17);
  } else {
    // Cloud
    g->drawCircle(x + 6, y + 9, 4);
    g->drawCircle(x + 11, y + 8, 5);
    g->drawBox(x + 4, y + 10, 11, 4);
  }
}

inline void renderPageClock(U8G2* g, int xOff) {
  g->setFont(u8g2_font_logisoso22_tn);
  g->drawStr(3 + xOff, 38, sysTel.clockStr.c_str());

  g->setFont(u8g2_font_6x10_tr);
  String sec = ":" + sysTel.secStr;
  g->drawStr(74 + xOff, 38, sec.c_str());

  if (sysTel.hasWeather) {
    drawWeatherIcon(g, 96 + xOff, 14, sysTel.weatherCode);
    char wt[10];
    snprintf(wt, sizeof(wt), "%dC", sysTel.weatherTemp);
    g->drawStr(98 + xOff, 40, wt);
  }

  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(3 + xOff, 49, sysTel.dateStr.c_str());
  if (sysTel.nextEvent.length()) {
    drawMarqueeText(g, 3 + xOff, 58, 122, sysTel.nextEvent);
  } else {
    g->drawStr(3 + xOff, 58, "1x:Saver  2x:Play/Pause");
  }
}

inline void renderSinglePage(U8G2* g, HudPage p, int xOff) {
  switch (p) {
    case PAGE_MEDIA:    renderPageMedia(g, xOff); break;
    case PAGE_VITALS:   renderPageVitals(g, xOff); break;
    case PAGE_NETWORK:  renderPageNetwork(g, xOff); break;
    case PAGE_NOTIFS:   renderPageNotifs(g, xOff); break;
    case PAGE_POMODORO: renderPagePomodoro(g, xOff); break;
    case PAGE_ACTIONS:  renderPageActions(g, xOff); break;
    case PAGE_CLOCK:    renderPageClock(g, xOff); break;
    default: break;
  }
}

// --------------------------------------------------------------------
// Overlays: Jump Dock, Notification Toast, OSD Splash
// --------------------------------------------------------------------
inline void drawJumpDock(U8G2* g) {
  static const char* names[PAGE_COUNT] = {
    "Media", "Vitals", "Net", "Notif", "Focus", "Exec", "Clock"
  };
  g->setDrawColor(0);
  g->drawRBox(8, 11, 112, 47, 4);
  g->setDrawColor(1);
  g->drawRFrame(8, 11, 112, 47, 4);

  g->setFont(u8g2_font_5x7_tr);
  g->drawStr(14, 20, "JUMP TO PAGE:");
  for (int i = 0; i < PAGE_COUNT; i++) {
    int col = i % 4;
    int row = i / 4;
    int bx = 12 + col * 26;
    int by = 24 + row * 15;
    if (i == (int)hudState.dockCursor) {
      g->drawRBox(bx, by, 25, 12, 2);
      g->setDrawColor(0);
      g->drawStr(bx + 2, by + 9, names[i]);
      g->setDrawColor(1);
    } else {
      g->drawRFrame(bx, by, 25, 12, 2);
      g->drawStr(bx + 2, by + 9, names[i]);
    }
  }
}

inline void drawToastOverlay(U8G2* g) {
  if (!hudState.toastActive) return;
  if (millis() > hudState.toastUntilMs) {
    hudState.toastActive = false;
    return;
  }
  g->setDrawColor(0);
  g->drawBox(2, 0, 124, 26);
  g->setDrawColor(1);
  g->drawRFrame(2, 0, 124, 26, 3);
  g->drawRFrame(3, 1, 122, 24, 2);

  g->setFont(u8g2_font_5x7_tr);
  String hdr = hudState.toastItem.app + ": " + hudState.toastItem.title;
  drawMarqueeText(g, 7, 10, 114, hdr);
  drawMarqueeText(g, 7, 20, 114, hudState.toastItem.body);
}

inline void drawOsdOverlay(U8G2* g) {
  if (millis() > hudState.osdUntilMs || !hudState.osdText.length()) return;
  g->setFont(u8g2_font_6x10_tr);
  int w = g->getStrWidth(hudState.osdText.c_str()) + 14;
  int x = (128 - w) / 2;
  g->setDrawColor(0);
  g->drawRBox(x, 22, w, 18, 4);
  g->setDrawColor(1);
  g->drawRFrame(x, 22, w, 18, 4);
  g->drawStr(x + 7, 35, hudState.osdText.c_str());
}

inline void render(U8G2* g) {
  if (!g) return;
  updateSpectrumPhysics();
  g->clearBuffer();

  if (hudState.inScreensaver) {
    Screensavers::render(g);
  } else {
    drawStatusBar(g);

    unsigned long elapsed = millis() - hudState.transitionStartMs;
    if (elapsed < PAGE_TRANSITION_MS && hudState.prevPage != hudState.currentPage) {
      float t = (float)elapsed / (float)PAGE_TRANSITION_MS;
      float ease = 1.0f - (1.0f - t) * (1.0f - t); // Ease-out quad
      int shift = (int)(ease * 128.0f) * hudState.transitionDir;
      g->setClipWindow(0, 11, 128, 60);
      renderSinglePage(g, hudState.prevPage, -shift);
      renderSinglePage(g, hudState.currentPage, (128 * hudState.transitionDir) - shift);
      g->setMaxClipWindow();
    } else {
      renderSinglePage(g, hudState.currentPage, 0);
    }

    drawPageDots(g);
    if (hudState.inJumpDock) drawJumpDock(g);
  }

  drawToastOverlay(g);
  drawOsdOverlay(g);
  g->sendBuffer();
}

} // namespace HudRenderer
