#pragma once
#include "config.h"
#include "qrcode.h"

// ====================================================================
// OLED DISPLAY ENGINE & 7 MODERN WATCH FACES
// ====================================================================

static float animWave = 0.0f;

inline String formatTime(int sec) {
  if (sec < 0) sec = 0;
  int m = sec / 60;
  int s = sec % 60;
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
  return String(buf);
}

inline String getUptimeString() {
  unsigned long s = millis() / 1000;
  int h = s / 3600;
  int m = (s % 3600) / 60;
  int sec = s % 60;
  char buf[16];
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", h, m, sec);
  return String(buf);
}

inline void triggerOSD(String msg, unsigned long ms) {
  osdMsg = msg;
  osdUntil = millis() + ms;
}

inline void renderOSD() {
  if (osdMsg.length() > 0 && millis() < osdUntil) {
    u8g2.setFont(u8g2_font_helvB10_tr);
    int w = u8g2.getStrWidth(osdMsg.c_str());
    int boxW = w + 16;
    int boxH = 22;
    int boxX = (128 - boxW) / 2;
    int boxY = (64 - boxH) / 2;

    u8g2.setDrawColor(0);
    u8g2.drawBox(boxX - 1, boxY - 1, boxW + 2, boxH + 2);
    u8g2.setDrawColor(1);
    u8g2.drawFrame(boxX, boxY, boxW, boxH);
    u8g2.drawFrame(boxX + 1, boxY + 1, boxW - 2, boxH - 2);
    u8g2.drawStr(boxX + 8, boxY + 15, osdMsg.c_str());
  }
}

inline ClockTimeData getClockTime() {
  ClockTimeData ct;
  struct tm t;
  ct.isNtp = getLocalTime(&t, 5);
  if (ct.isNtp) {
    ct.hour = t.tm_hour;
    ct.minute = t.tm_min;
    ct.second = t.tm_sec;
    ct.day = t.tm_mday;
    ct.month = t.tm_mon + 1;
    ct.year = t.tm_year + 1900;
    ct.wday = t.tm_wday;
    strftime(ct.timeStr, sizeof(ct.timeStr), "%H:%M", &t);
    snprintf(ct.secStr, sizeof(ct.secStr), "%02d", ct.second);
    strftime(ct.dateStr, sizeof(ct.dateStr), "%a, %d %b", &t);
    strftime(ct.dayStr, sizeof(ct.dayStr), "%a", &t);
    snprintf(ct.fullDateStr, sizeof(ct.fullDateStr), "%02d.%02d.%04d", ct.day, ct.month, ct.year);
  } else {
    unsigned long sec = millis() / 1000;
    ct.hour = (sec / 3600) % 24;
    ct.minute = (sec / 60) % 60;
    ct.second = sec % 60;
    ct.day = 8;
    ct.month = 11;
    ct.year = 2026;
    ct.wday = 0;
    snprintf(ct.timeStr, sizeof(ct.timeStr), "%02d:%02d", ct.hour, ct.minute);
    snprintf(ct.secStr, sizeof(ct.secStr), "%02d", ct.second);
    snprintf(ct.dateStr, sizeof(ct.dateStr), "SUN, 08 NOV");
    snprintf(ct.dayStr, sizeof(ct.dayStr), "SUN");
    snprintf(ct.fullDateStr, sizeof(ct.fullDateStr), "08.11.2026");
  }
  return ct;
}

// ----------------------------------------------------
// WATCH FACE 0: Studio Minimalist (Braun / Teenage Engineering)
// ----------------------------------------------------
inline void renderWatchFaceStudio() {
  ClockTimeData ct = getClockTime();

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(2, 6);
  if (WiFi.status() == WL_CONNECTED) {
    u8g2.print("WIFI ");
    int rssi = WiFi.RSSI();
    u8g2.print(constrain(map(rssi, -90, -40, 0, 100), 0, 100));
    u8g2.print("%");
  } else {
    u8g2.print("LUMIOS STUDIO");
  }

  u8g2.setCursor(94, 6);
  if (bleKeyboard.isConnected()) u8g2.print("BT • ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");

  u8g2.drawHLine(0, 8, 128);

  u8g2.setFont(u8g2_font_logisoso24_tn);
  int tw = u8g2.getStrWidth(ct.timeStr);
  int startX = (128 - (tw + 18)) / 2;
  u8g2.drawStr(startX, 37, ct.timeStr);

  u8g2.setFont(u8g2_font_helvB10_tn);
  u8g2.drawStr(startX + tw + 4, 25, ct.secStr);
  u8g2.drawDisc(startX + tw + 10, 32, 2);

  int barX = 16;
  int barW = 96;
  u8g2.drawHLine(barX, 42, barW);
  int secFill = (ct.second * barW) / 60;
  if (secFill > 0) {
    u8g2.drawBox(barX, 41, secFill, 3);
  }
  u8g2.drawDisc(barX + secFill, 42, 2);

  u8g2.setFont(u8g2_font_6x10_tr);
  int dw = u8g2.getStrWidth(ct.dateStr);
  u8g2.drawStr((128 - dw) / 2, 56, ct.dateStr);

  u8g2.setFont(u8g2_font_4x6_tr);
  float temp = temperatureRead();
  u8g2.setCursor(2, 63);
  u8g2.print((int)temp);
  u8g2.print("C");

  u8g2.setCursor(96, 63);
  u8g2.print(getUptimeString());
}

// ----------------------------------------------------
// WATCH FACE 1: Chronos Duo (Precision Horology Dial + Digital Stack)
// ----------------------------------------------------
inline void renderWatchFaceChronos() {
  ClockTimeData ct = getClockTime();

  const int cx = 31;
  const int cy = 31;
  const int r = 28;

  u8g2.drawCircle(cx, cy, r);
  u8g2.drawCircle(cx, cy, r - 1);

  u8g2.drawVLine(cx, cy - r + 2, 3);
  u8g2.drawVLine(cx, cy + r - 4, 3);
  u8g2.drawHLine(cx + r - 4, cy, 3);
  u8g2.drawHLine(cx - r + 2, cy, 3);

  u8g2.drawPixel(cx + 17, cy - 17);
  u8g2.drawPixel(cx + 17, cy + 17);
  u8g2.drawPixel(cx - 17, cy - 17);
  u8g2.drawPixel(cx - 17, cy + 17);

  float hAngle = (ct.hour % 12 + ct.minute / 60.0f) * 30.0f * 0.0174533f - 1.570796f;
  int hx = cx + (int)(cos(hAngle) * 14.0f);
  int hy = cy + (int)(sin(hAngle) * 14.0f);
  u8g2.drawLine(cx, cy, hx, hy);
  u8g2.drawLine(cx + 1, cy, hx, hy);

  float mAngle = (ct.minute + ct.second / 60.0f) * 6.0f * 0.0174533f - 1.570796f;
  int mx = cx + (int)(cos(mAngle) * 22.0f);
  int my = cy + (int)(sin(mAngle) * 22.0f);
  u8g2.drawLine(cx, cy, mx, my);

  float sAngle = ct.second * 6.0f * 0.0174533f - 1.570796f;
  int sx = cx + (int)(cos(sAngle) * 23.0f);
  int sy = cy + (int)(sin(sAngle) * 23.0f);
  u8g2.drawDisc(sx, sy, 2);
  u8g2.drawDisc(cx, cy, 2);

  for (int y = 2; y < 62; y += 3) {
    u8g2.drawPixel(64, y);
  }

  u8g2.drawRBox(68, 4, 56, 12, 2);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_6x10_tr);
  char dayDateBuf[16];
  snprintf(dayDateBuf, sizeof(dayDateBuf), "%s %02d", ct.dayStr, ct.day);
  int ddw = u8g2.getStrWidth(dayDateBuf);
  u8g2.drawStr(68 + (56 - ddw) / 2, 13, dayDateBuf);
  u8g2.setDrawColor(1);

  u8g2.setFont(u8g2_font_helvB14_tr);
  u8g2.drawStr(69, 32, ct.timeStr);

  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.setCursor(69, 44);
  u8g2.print(":");
  u8g2.print(ct.secStr);
  u8g2.print(" ");
  char monBuf[8];
  struct tm tmpTime;
  if (ct.isNtp && getLocalTime(&tmpTime, 0)) {
    strftime(monBuf, sizeof(monBuf), "%b", &tmpTime);
    for (int i = 0; monBuf[i]; i++) monBuf[i] = toupper((unsigned char)monBuf[i]);
    u8g2.print(monBuf);
  } else {
    u8g2.print("NOV");
  }

  u8g2.drawHLine(68, 48, 56);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(69, 56);
  u8g2.print("TMP ");
  u8g2.print((int)temperatureRead());
  u8g2.print("C");

  u8g2.setCursor(69, 63);
  u8g2.print("DESK ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");
}

// ----------------------------------------------------
// WATCH FACE 2: Bauhaus Typography (Swiss Architectural)
// ----------------------------------------------------
inline void renderWatchFaceBauhaus() {
  ClockTimeData ct = getClockTime();

  char hrBuf[4];
  char mnBuf[4];
  snprintf(hrBuf, sizeof(hrBuf), "%02d", ct.hour);
  snprintf(mnBuf, sizeof(mnBuf), "%02d", ct.minute);

  u8g2.setFont(u8g2_font_logisoso24_tn);
  u8g2.drawStr(4, 28, hrBuf);
  u8g2.drawStr(4, 58, mnBuf);

  u8g2.drawBox(48, 3, 2, 58);

  u8g2.drawRBox(54, 4, 70, 13, 2);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_6x10_tr);
  char dayBanner[16];
  snprintf(dayBanner, sizeof(dayBanner), "• %s •", ct.dayStr);
  int bw = u8g2.getStrWidth(dayBanner);
  u8g2.drawStr(54 + (70 - bw) / 2, 14, dayBanner);
  u8g2.setDrawColor(1);

  u8g2.setFont(u8g2_font_7x14B_tr);
  u8g2.drawStr(54, 30, ct.fullDateStr);

  u8g2.drawFrame(54, 36, 70, 7);
  int sW = (ct.second * 66) / 60;
  if (sW > 0) u8g2.drawBox(56, 38, sW, 3);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(54, 51);
  u8g2.print("SECOND ");
  u8g2.print(ct.secStr);
  u8g2.print("/60");

  u8g2.setCursor(54, 61);
  u8g2.print("LIGHT: ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");
  u8g2.setCursor(102, 61);
  u8g2.print((int)temperatureRead());
  u8g2.print("C");
}

// ----------------------------------------------------
// WATCH FACE 3: Cyber Orbit HUD (Sci-Fi Cyberpunk Desk Terminal)
// ----------------------------------------------------
inline void renderWatchFaceCyberHUD() {
  ClockTimeData ct = getClockTime();

  u8g2.drawHLine(0, 0, 8);
  u8g2.drawVLine(0, 0, 8);
  u8g2.drawHLine(120, 0, 8);
  u8g2.drawVLine(127, 0, 8);
  u8g2.drawHLine(0, 63, 8);
  u8g2.drawVLine(0, 56, 8);
  u8g2.drawHLine(120, 63, 8);
  u8g2.drawVLine(127, 56, 8);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(12, 6);
  u8g2.print("SYS:ONLINE");

  u8g2.setCursor(76, 6);
  u8g2.print("WIFI:");
  u8g2.print(WiFi.status() == WL_CONNECTED ? String(constrain(map(WiFi.RSSI(), -90, -40, 0, 100), 0, 100)) + "%" : "OFF");

  u8g2.drawFrame(10, 10, 108, 28);
  u8g2.drawFrame(12, 12, 104, 24);

  char fullTime[16];
  snprintf(fullTime, sizeof(fullTime), "%02d:%02d:%02d", ct.hour, ct.minute, ct.second);
  u8g2.setFont(u8g2_font_7x14B_tr);
  int tw = u8g2.getStrWidth(fullTime);
  u8g2.drawStr(10 + (108 - tw) / 2, 28, fullTime);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(10, 45);
  u8g2.print("RAM");
  u8g2.drawFrame(28, 41, 40, 5);
  uint32_t freeH = ESP.getFreeHeap() / 1024;
  int ramW = constrain(map(freeH, 50, 320, 0, 38), 2, 38);
  u8g2.drawBox(29, 42, ramW, 3);

  u8g2.setCursor(72, 45);
  u8g2.print("TMP");
  u8g2.drawFrame(90, 41, 28, 5);
  int tmpW = constrain(map((int)temperatureRead(), 20, 70, 0, 26), 2, 26);
  u8g2.drawBox(91, 42, tmpW, 3);

  u8g2.drawHLine(10, 50, 108);

  u8g2.setCursor(12, 59);
  u8g2.print(ct.dateStr);

  u8g2.setCursor(82, 59);
  u8g2.print("LED:");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");
}

// ----------------------------------------------------
// WATCH FACE 4: Neo-Brutalist Horizon (Astronomical Diurnal Progression)
// ----------------------------------------------------
inline void renderWatchFaceNeoHorizon() {
  ClockTimeData ct = getClockTime();

  u8g2.drawRBox(2, 1, 30, 9, 2);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_5x7_tr);
  int dw = u8g2.getStrWidth(ct.dayStr);
  u8g2.drawStr(2 + (30 - dw) / 2, 8, ct.dayStr);
  u8g2.setDrawColor(1);

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(36, 8, ct.fullDateStr);

  u8g2.setCursor(96, 8);
  u8g2.print("LED ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");

  u8g2.drawHLine(2, 11, 124);

  u8g2.setFont(u8g2_font_logisoso24_tn);
  int tw = u8g2.getStrWidth(ct.timeStr);
  u8g2.drawStr(4, 38, ct.timeStr);

  int rightX = 4 + tw + 6;
  u8g2.setFont(u8g2_font_helvB10_tn);
  u8g2.drawStr(rightX, 26, ct.secStr);
  u8g2.drawDisc(rightX + 16, 23, 2);

  u8g2.drawFrame(rightX, 29, 26, 9);
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.drawStr(rightX + 3, 36, "24HR");

  float dayProgress = (ct.hour * 3600.0f + ct.minute * 60.0f + ct.second) / 86400.0f;
  int barW = 120;
  int progFill = (int)(dayProgress * barW);
  progFill = constrain(progFill, 0, barW);

  u8g2.drawFrame(4, 43, barW, 6);
  if (progFill > 0) {
    u8g2.drawBox(4, 43, progFill, 6);
  }
  u8g2.drawDisc(4 + progFill, 46, 2);

  u8g2.drawVLine(4 + (barW * 6) / 24, 49, 2);
  u8g2.drawVLine(4 + (barW * 12) / 24, 49, 3);
  u8g2.drawVLine(4 + (barW * 18) / 24, 49, 2);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(4, 60);
  u8g2.print("CHIP ");
  u8g2.print((int)temperatureRead());
  u8g2.print("C");

  u8g2.setCursor(46, 60);
  u8g2.print("DAY ");
  u8g2.print((int)(dayProgress * 100));
  u8g2.print("%");

  u8g2.setCursor(90, 60);
  u8g2.print("WIFI ");
  u8g2.print(WiFi.status() == WL_CONNECTED ? String(constrain(map(WiFi.RSSI(), -90, -40, 0, 100), 0, 100)) + "%" : "OFF");
}

// ----------------------------------------------------
// WATCH FACE 5: Aviator Flieger Pilot Dial (Cockpit Instrument Dual Dial)
// ----------------------------------------------------
inline void renderWatchFaceAviator() {
  ClockTimeData ct = getClockTime();

  const int cx = 31;
  const int cy = 31;
  const int r = 28;

  u8g2.drawCircle(cx, cy, r);
  u8g2.drawCircle(cx, cy, 20);

  u8g2.drawTriangle(cx, cy - r + 2, cx - 3, cy - r + 7, cx + 3, cy - r + 7);
  u8g2.drawPixel(cx - 5, cy - r + 5);
  u8g2.drawPixel(cx + 5, cy - r + 5);

  u8g2.drawHLine(cx + r - 5, cy, 4);
  u8g2.drawHLine(cx - r + 1, cy, 4);
  u8g2.drawVLine(cx, cy + r - 5, 4);

  float hAngle = (ct.hour % 12 + ct.minute / 60.0f) * 30.0f * 0.0174533f - 1.570796f;
  int hx = cx + (int)(cos(hAngle) * 13.0f);
  int hy = cy + (int)(sin(hAngle) * 13.0f);
  u8g2.drawLine(cx, cy, hx, hy);
  u8g2.drawLine(cx + 1, cy, hx, hy);

  float mAngle = (ct.minute + ct.second / 60.0f) * 6.0f * 0.0174533f - 1.570796f;
  int mx = cx + (int)(cos(mAngle) * 22.0f);
  int my = cy + (int)(sin(mAngle) * 22.0f);
  u8g2.drawLine(cx, cy, mx, my);

  float sAngle = ct.second * 6.0f * 0.0174533f - 1.570796f;
  int sx = cx + (int)(cos(sAngle) * 24.0f);
  int sy = cy + (int)(sin(sAngle) * 24.0f);
  int tx = cx - (int)(cos(sAngle) * 6.0f);
  int ty = cy - (int)(sin(sAngle) * 6.0f);
  u8g2.drawLine(tx, ty, sx, sy);
  u8g2.drawDisc(sx, sy, 1);
  u8g2.drawDisc(cx, cy, 2);

  for (int y = 0; y < 64; y += 4) {
    u8g2.drawPixel(63, y);
    u8g2.drawPixel(63, y + 1);
  }

  u8g2.drawRBox(66, 2, 60, 11, 2);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_5x8_tr);
  char fltHdr[16];
  snprintf(fltHdr, sizeof(fltHdr), "%s %02d", ct.dayStr, ct.day);
  int fw = u8g2.getStrWidth(fltHdr);
  u8g2.drawStr(66 + (60 - fw) / 2, 10, fltHdr);
  u8g2.setDrawColor(1);

  char chronoTime[16];
  snprintf(chronoTime, sizeof(chronoTime), "%02d:%02d:%02d", ct.hour, ct.minute, ct.second);
  u8g2.setFont(u8g2_font_7x14B_tr);
  u8g2.drawStr(67, 26, chronoTime);

  u8g2.drawHLine(66, 31, 60);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(67, 39);
  u8g2.print("CHIP-ALT ");
  u8g2.print((int)temperatureRead());
  u8g2.print("C");

  u8g2.setCursor(67, 48);
  u8g2.print("LUX ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "0%");

  int rssi = WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : -100;
  u8g2.drawBox(116, 46, 2, 2);
  if (rssi > -75) u8g2.drawBox(120, 44, 2, 4);
  if (rssi > -60) u8g2.drawBox(124, 42, 2, 6);

  u8g2.drawHLine(66, 52, 60);

  u8g2.setCursor(67, 61);
  u8g2.print("UP ");
  u8g2.print(getUptimeString());
}

// ----------------------------------------------------
// WATCH FACE 6: Neo-Tokyo Cyber Matrix (Japanese Tactical Wristwatch)
// ----------------------------------------------------
inline void renderWatchFaceNeoTokyo() {
  ClockTimeData ct = getClockTime();

  u8g2.drawLine(3, 0, 124, 0);
  u8g2.drawLine(3, 63, 124, 63);
  u8g2.drawLine(0, 3, 0, 60);
  u8g2.drawLine(127, 3, 127, 60);
  u8g2.drawLine(0, 3, 3, 0);
  u8g2.drawLine(124, 0, 127, 3);
  u8g2.drawLine(0, 60, 3, 63);
  u8g2.drawLine(124, 63, 127, 60);

  u8g2.drawBox(5, 3, 44, 8);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.drawStr(8, 9, "TOKYO // 01");
  u8g2.setDrawColor(1);

  int pulse = ct.second % 10;
  for (int b = 0; b < 10; b++) {
    int bx = 56 + b * 6;
    if (b <= pulse) {
      u8g2.drawBox(bx, 4, 4, 6);
    } else {
      u8g2.drawFrame(bx, 4, 4, 6);
    }
  }

  u8g2.drawHLine(4, 13, 120);

  u8g2.setFont(u8g2_font_logisoso24_tn);
  u8g2.drawStr(6, 41, ct.timeStr);

  int secBoxX = 86;
  u8g2.drawRFrame(secBoxX, 17, 36, 17, 2);
  u8g2.setFont(u8g2_font_helvB10_tn);
  u8g2.drawStr(secBoxX + 5, 30, ct.secStr);
  u8g2.drawDisc(secBoxX + 26, 25, 2);

  u8g2.setFont(u8g2_font_5x7_tr);
  char dayDateStr[16];
  snprintf(dayDateStr, sizeof(dayDateStr), "%s %02d", ct.dayStr, ct.day);
  u8g2.drawStr(secBoxX, 42, dayDateStr);

  u8g2.drawHLine(4, 46, 120);
  u8g2.setFont(u8g2_font_4x6_tr);

  u8g2.setCursor(6, 54);
  u8g2.print("SYS.OK");

  u8g2.setCursor(44, 54);
  u8g2.print("HEAP ");
  u8g2.print(ESP.getFreeHeap() / 1024);
  u8g2.print("K");

  u8g2.setCursor(90, 54);
  u8g2.print("TMP ");
  u8g2.print((int)temperatureRead());
  u8g2.print("C");

  u8g2.setCursor(6, 61);
  u8g2.print("DESK: ");
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");

  u8g2.setCursor(68, 61);
  u8g2.print(ct.fullDateStr);
}

// ----------------------------------------------------
// WATCH FACE 7: Zen Minimal (Dieter Rams & Japanese Horology)
// ----------------------------------------------------
inline void renderWatchFaceZenMinimal() {
  ClockTimeData ct = getClockTime();

  // Top Minimal Header: Centered date with subtle bullets
  u8g2.setFont(u8g2_font_6x10_tr);
  char zenHeader[24];
  snprintf(zenHeader, sizeof(zenHeader), "%s  ·  %02d %s", ct.dayStr, ct.day, ct.month == 11 ? "NOV" : (ct.month == 12 ? "DEC" : "OCT"));
  int hw = u8g2.getStrWidth(zenHeader);
  u8g2.drawStr((128 - hw) / 2, 11, zenHeader);

  // Hairline subtle divider
  u8g2.drawHLine(36, 15, 56);

  // Big Elegant Centered Time
  u8g2.setFont(u8g2_font_logisoso24_tn);
  int tw = u8g2.getStrWidth(ct.timeStr);
  int tx = (128 - tw) / 2;
  u8g2.drawStr(tx, 45, ct.timeStr);

  // Breathing Second Beacon (Hollow on odd, solid disc on even)
  if (ct.second % 2 == 0) {
    u8g2.drawDisc(tx + tw + 6, 26, 2);
  } else {
    u8g2.drawCircle(tx + tw + 6, 26, 2);
  }

  // Bottom Zen Telemetry
  u8g2.setFont(u8g2_font_4x6_tr);
  char zenFooter[32];
  snprintf(zenFooter, sizeof(zenFooter), "%d°C   ·   %s   ·   %02ds", 
           (int)temperatureRead(), 
           powerOn ? (String(map(brightness, 0, 255, 0, 100)) + "%").c_str() : "OFF",
           ct.second);
  int fw = u8g2.getStrWidth(zenFooter);
  u8g2.drawStr((128 - fw) / 2, 59, zenFooter);
}

// Router for Clock Telemetry Mode
inline void renderClockTelemetryHUD() {
  switch (clockFace) {
    case 1:
      renderWatchFaceChronos();
      break;
    case 2:
      renderWatchFaceBauhaus();
      break;
    case 3:
      renderWatchFaceCyberHUD();
      break;
    case 4:
      renderWatchFaceNeoHorizon();
      break;
    case 5:
      renderWatchFaceAviator();
      break;
    case 6:
      renderWatchFaceNeoTokyo();
      break;
    case 7:
      renderWatchFaceZenMinimal();
      break;
    case 0:
    default:
      renderWatchFaceStudio();
      break;
  }
}

// ----------------------------------------------------
// MODE 0: Dedicated Now Playing Music HUD
// ----------------------------------------------------
inline void renderMusicPlayerHUD() {
  if (oledArtPos == 0) {
    // 1. Left Half (0..63, 0..63): Edge-to-edge borderless pixelated/dithered artwork
    if (hasAlbumArt) {
      if (currentArtWidth == 64) u8g2.drawXBMP(0, 0, 64, 64, currentAlbumArt);
      else u8g2.drawXBMP(0, 8, 48, 48, currentAlbumArt);
    } else {
      // Seamless 64x64 pixelated/dithered jacket art without any borders
      u8g2.drawXBMP(0, 0, 64, 64, default_album_art_64);
    }
    // No divider line - edge-to-edge seamless artwork

    int rx = 66;
    int rw = 62;

    if (oledShowIcon) {
      if (mediaApp.indexOf("spot") >= 0) u8g2.drawXBMP(rx, 0, 10, 10, icon_spotify_10);
      else if (mediaApp.indexOf("you") >= 0 || mediaApp.indexOf("tube") >= 0 || mediaApp.indexOf("chrom") >= 0 || mediaApp.indexOf("brav") >= 0) u8g2.drawXBMP(rx, 0, 10, 10, icon_youtube_10);
      else u8g2.drawXBMP(rx, 0, 10, 10, icon_music_10);
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(oledShowIcon ? rx + 12 : rx, 7);
    u8g2.print(mediaPlaying ? "PLAYING" : "PAUSED");

    u8g2.setCursor(114, 7);
    if (bleKeyboard.isConnected()) u8g2.print("BT");
    else if (!powerOn) u8g2.print("OFF");
    else { u8g2.print(map(brightness, 0, 255, 0, 100)); u8g2.print("%"); }

    u8g2.setFont(u8g2_font_6x10_tr);
    int titleWidth = u8g2.getStrWidth(mediaTitle.c_str());
    int maxW = rw - 1;
    if (titleWidth > maxW) {
      if (millis() - lastScrollTime > 120) {
        lastScrollTime = millis();
        scrollOffset++;
        if (scrollOffset > titleWidth + 14) scrollOffset = -maxW;
      }
      u8g2.setClipWindow(rx, 9, 127, 20);
      u8g2.drawStr(rx - scrollOffset, 18, mediaTitle.c_str());
      u8g2.setMaxClipWindow();
    } else {
      u8g2.drawStr(rx, 18, mediaTitle.c_str());
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(rx, 26);
    u8g2.print(mediaArtist.substring(0, 14));

    if (oledShowProgress) {
      u8g2.drawHLine(rx, 30, rw);
      int progressW = (mediaDur > 0) ? map(constrain(mediaPos, 0, mediaDur), 0, mediaDur, 0, rw) : 0;
      if (progressW > 0) u8g2.drawBox(rx, 29, progressW, 3);

      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(rx, 38);
      u8g2.print(formatTime(mediaPos));
      u8g2.print("/");
      u8g2.print(formatTime(mediaDur));
    }

    if (oledVisStyle == 1) {
      animWave += 0.24;
      int prevX = rx;
      int prevY = 51;
      float amp = mediaPlaying ? 9.0 : 1.0;
      for (int x = rx; x < 128; x += 4) u8g2.drawPixel(x, 51);
      for (int x = rx; x < 128; x++) {
        float dx = (x - rx);
        float w1 = sin((dx * 0.26) + animWave);
        float w2 = sin((dx * 0.12) - (animWave * 1.3)) * 0.45;
        int y = 51 + (int)((w1 + w2) * amp);
        y = constrain(y, 40, 63);
        if (x > rx) u8g2.drawLine(prevX, prevY, x, y);
        prevX = x;
        prevY = y;
      }
    } else if (oledVisStyle == 0) {
      animWave += 0.22;
      for (int x = rx; x < 127; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.3) + animWave) * 9.0) + 2, 2, 22) : 2;
        u8g2.drawBox(x, 63 - h, 3, h);
      }
    } else if (oledVisStyle == 2) {
      animWave += 0.22;
      for (int x = rx; x < 127; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.35) + animWave) * 9.0) + 2, 2, 20) : 2;
        u8g2.drawBox(x, 63 - h, 2, 2);
      }
    }
  } else if (oledArtPos == 1) {
    if (hasAlbumArt) {
      if (currentArtWidth == 64) u8g2.drawXBMP(64, 0, 64, 64, currentAlbumArt);
      else u8g2.drawXBMP(64, 8, 48, 48, currentAlbumArt);
    } else {
      u8g2.drawXBMP(64, 0, 64, 64, default_album_art_64);
    }
    if (oledShowDivider) u8g2.drawVLine(63, 0, 64);

    int lx = 2;
    int lw = 59;

    if (oledShowIcon) {
      if (mediaApp.indexOf("spot") >= 0) u8g2.drawXBMP(lx, 0, 10, 10, icon_spotify_10);
      else if (mediaApp.indexOf("you") >= 0 || mediaApp.indexOf("tube") >= 0) u8g2.drawXBMP(lx, 0, 10, 10, icon_youtube_10);
      else u8g2.drawXBMP(lx, 0, 10, 10, icon_music_10);
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(oledShowIcon ? lx + 12 : lx, 7);
    u8g2.print(mediaPlaying ? "PLAYING" : "PAUSED");

    u8g2.setCursor(48, 7);
    if (bleKeyboard.isConnected()) u8g2.print("BT");
    else if (!powerOn) u8g2.print("OFF");
    else { u8g2.print(map(brightness, 0, 255, 0, 100)); u8g2.print("%"); }

    u8g2.setFont(u8g2_font_6x10_tr);
    int titleWidth = u8g2.getStrWidth(mediaTitle.c_str());
    int maxW = lw - 1;
    if (titleWidth > maxW) {
      if (millis() - lastScrollTime > 120) {
        lastScrollTime = millis();
        scrollOffset++;
        if (scrollOffset > titleWidth + 14) scrollOffset = -maxW;
      }
      u8g2.setClipWindow(0, 9, 62, 20);
      u8g2.drawStr(lx - scrollOffset, 18, mediaTitle.c_str());
      u8g2.setMaxClipWindow();
    } else {
      u8g2.drawStr(lx, 18, mediaTitle.c_str());
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(lx, 26);
    u8g2.print(mediaArtist.substring(0, 14));

    if (oledShowProgress) {
      u8g2.drawHLine(lx, 30, lw);
      int progressW = (mediaDur > 0) ? map(constrain(mediaPos, 0, mediaDur), 0, mediaDur, 0, lw) : 0;
      if (progressW > 0) u8g2.drawBox(lx, 29, progressW, 3);

      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(lx, 38);
      u8g2.print(formatTime(mediaPos));
      u8g2.print("/");
      u8g2.print(formatTime(mediaDur));
    }

    if (oledVisStyle == 1) {
      animWave += 0.24;
      int prevX = lx;
      int prevY = 51;
      float amp = mediaPlaying ? 9.0 : 1.0;
      for (int x = lx; x < 62; x += 4) u8g2.drawPixel(x, 51);
      for (int x = lx; x < 62; x++) {
        float dx = (x - lx);
        float w1 = sin((dx * 0.26) + animWave);
        float w2 = sin((dx * 0.12) - (animWave * 1.3)) * 0.45;
        int y = 51 + (int)((w1 + w2) * amp);
        y = constrain(y, 40, 63);
        if (x > lx) u8g2.drawLine(prevX, prevY, x, y);
        prevX = x;
        prevY = y;
      }
    } else if (oledVisStyle == 0) {
      animWave += 0.22;
      for (int x = lx; x < 61; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.3) + animWave) * 9.0) + 2, 2, 22) : 2;
        u8g2.drawBox(x, 63 - h, 3, h);
      }
    } else if (oledVisStyle == 2) {
      animWave += 0.22;
      for (int x = lx; x < 61; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.35) + animWave) * 9.0) + 2, 2, 20) : 2;
        u8g2.drawBox(x, 63 - h, 2, 2);
      }
    }
  } else {
    int fx = 4;
    int fw = 120;

    if (oledShowIcon) {
      if (mediaApp.indexOf("spot") >= 0) u8g2.drawXBMP(fx, 0, 10, 10, icon_spotify_10);
      else if (mediaApp.indexOf("you") >= 0 || mediaApp.indexOf("tube") >= 0) u8g2.drawXBMP(fx, 0, 10, 10, icon_youtube_10);
      else u8g2.drawXBMP(fx, 0, 10, 10, icon_music_10);
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(oledShowIcon ? fx + 14 : fx, 7);
    u8g2.print(mediaPlaying ? "NOW PLAYING" : "PAUSED");

    u8g2.setCursor(104, 7);
    if (bleKeyboard.isConnected()) u8g2.print("BT");
    else if (!powerOn) u8g2.print("OFF");
    else { u8g2.print(map(brightness, 0, 255, 0, 100)); u8g2.print("%"); }

    u8g2.setFont(u8g2_font_7x14B_tr);
    int titleWidth = u8g2.getStrWidth(mediaTitle.c_str());
    if (titleWidth > fw) {
      if (millis() - lastScrollTime > 120) {
        lastScrollTime = millis();
        scrollOffset++;
        if (scrollOffset > titleWidth + 20) scrollOffset = -fw;
      }
      u8g2.setClipWindow(fx, 10, 126, 26);
      u8g2.drawStr(fx - scrollOffset, 22, mediaTitle.c_str());
      u8g2.setMaxClipWindow();
    } else {
      u8g2.drawStr(fx, 22, mediaTitle.c_str());
    }

    u8g2.setFont(u8g2_font_5x8_tr);
    u8g2.setCursor(fx, 33);
    u8g2.print(mediaArtist);

    if (oledShowProgress) {
      u8g2.drawHLine(fx, 37, fw);
      int progressW = (mediaDur > 0) ? map(constrain(mediaPos, 0, mediaDur), 0, mediaDur, 0, fw) : 0;
      if (progressW > 0) u8g2.drawBox(fx, 36, progressW, 3);

      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(fx, 44);
      u8g2.print(formatTime(mediaPos));
      u8g2.print(" / ");
      u8g2.print(formatTime(mediaDur));
    }

    if (oledVisStyle == 1) {
      animWave += 0.22;
      int prevX = 0;
      int prevY = 53;
      float amp = mediaPlaying ? 8.5 : 1.0;
      for (int x = 0; x < 128; x += 4) u8g2.drawPixel(x, 53);
      for (int x = 0; x < 128; x++) {
        float w1 = sin((x * 0.18) + animWave);
        float w2 = sin((x * 0.08) - (animWave * 1.2)) * 0.45;
        int y = 53 + (int)((w1 + w2) * amp);
        y = constrain(y, 44, 63);
        if (x > 0) u8g2.drawLine(prevX, prevY, x, y);
        prevX = x;
        prevY = y;
      }
    } else if (oledVisStyle == 0) {
      animWave += 0.22;
      for (int x = 0; x < 127; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.22) + animWave) * 9.0) + 2, 2, 20) : 2;
        u8g2.drawBox(x, 63 - h, 3, h);
      }
    } else if (oledVisStyle == 2) {
      animWave += 0.22;
      for (int x = 0; x < 127; x += 4) {
        int h = mediaPlaying ? constrain((int)abs(sin((x * 0.25) + animWave) * 9.0) + 2, 2, 18) : 2;
        u8g2.drawBox(x, 63 - h, 2, 2);
      }
    }
  }
}

// ----------------------------------------------------
// MODE 2: Full 128px High-Density Audio Spectrum Visualizer
// ----------------------------------------------------
inline void renderFullSpectrumHUD() {
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(2, 7);
  u8g2.print("128-PX FULL SPECTRUM AUDIO");

  u8g2.setCursor(104, 7);
  u8g2.print(mediaPlaying ? "ACTIVE" : "IDLE");

  u8g2.drawHLine(0, 9, 128);

  static byte peakHold[32];
  static float peakHoldSpeed[32];
  animWave += 0.18;

  int startY = 63;
  for (int i = 0; i < 32; i++) {
    int bx = i * 4;
    int h = 2;
    if (mediaPlaying) {
      float f1 = sin(i * 0.35 + animWave) * 16.0;
      float f2 = cos(i * 0.18 - animWave * 1.4) * 10.0;
      float f3 = sin(i * 0.62 + animWave * 0.8) * 8.0;
      h = constrain((int)abs(f1 + f2 + f3) + 2, 2, 50);
    }
    if (h >= peakHold[i]) {
      peakHold[i] = h;
      peakHoldSpeed[i] = 0;
    } else {
      peakHoldSpeed[i] += 0.12;
      if (peakHold[i] > peakHoldSpeed[i]) peakHold[i] -= (byte)peakHoldSpeed[i];
      else peakHold[i] = 2;
    }
    u8g2.drawBox(bx, startY - h, 3, h);
    if (peakHold[i] > 3) {
      u8g2.drawBox(bx, startY - peakHold[i] - 1, 3, 1);
    }
  }
}

// ----------------------------------------------------
// MODE 3: Desk Lighting Ambient Mirror
// ----------------------------------------------------
inline void renderAmbientMirrorHUD() {
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(2, 7);
  u8g2.print("DESK LIGHTING AMBIENT MIRROR");
  u8g2.drawHLine(0, 9, 128);

  const char* eName = (currentEffect >= 0 && currentEffect < NUM_EFFECTS) ? effectNames[currentEffect] : "Dynamic FX";

  u8g2.setFont(u8g2_font_6x12_tr);
  u8g2.setCursor(4, 22);
  u8g2.print("FX: ");
  u8g2.print(eName);

  u8g2.drawRFrame(2, 27, 124, 8, 2);
  if (powerOn && brightness > 5) {
    for (int l = 0; l < 59; l += 2) {
      int px = 4 + (l * 2);
      if (px < 122) {
        u8g2.drawBox(px, 29, 2, 4);
      }
    }
  }

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(4, 45);
  u8g2.print("RGB: (");
  u8g2.print(redVal); u8g2.print(","); u8g2.print(greenVal); u8g2.print(","); u8g2.print(blueVal);
  u8g2.print(")");

  char hexBuf[10];
  snprintf(hexBuf, sizeof(hexBuf), "#%02X%02X%02X", redVal, greenVal, blueVal);
  u8g2.setCursor(88, 45);
  u8g2.print(hexBuf);

  u8g2.drawFrame(4, 52, 85, 6);
  int bW = map(brightness, 0, 255, 0, 83);
  if (powerOn && bW > 0) u8g2.drawBox(5, 53, bW, 4);

  u8g2.setCursor(94, 58);
  u8g2.print(powerOn ? String(map(brightness, 0, 255, 0, 100)) + "%" : "OFF");
}

// ----------------------------------------------------
// MODE 4: Custom Banner & Marquee Ticker
// ----------------------------------------------------
inline void renderCustomBannerHUD() {
  u8g2.drawFrame(0, 0, 128, 64);
  u8g2.drawFrame(2, 2, 124, 60);

  u8g2.drawBox(0, 0, 5, 5);
  u8g2.drawBox(123, 0, 5, 5);
  u8g2.drawBox(0, 59, 5, 5);
  u8g2.drawBox(123, 59, 5, 5);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.drawStr(34, 9, "★ LUMIOS HUD ★");
  u8g2.drawStr(32, 58, "• DESK STUDIO •");

  u8g2.setFont(u8g2_font_7x14B_tr);
  int msgW = u8g2.getStrWidth(oledCustomText.c_str());
  if (msgW <= 112) {
    u8g2.drawStr((128 - msgW) / 2, 36, oledCustomText.c_str());
  } else {
    if (millis() - lastBannerScroll > 120) {
      lastBannerScroll = millis();
      bannerScrollOffset++;
      if (bannerScrollOffset > msgW + 20) bannerScrollOffset = -112;
    }
    u8g2.setClipWindow(5, 15, 122, 45);
    u8g2.drawStr(6 - bannerScrollOffset, 36, oledCustomText.c_str());
    u8g2.setMaxClipWindow();
  }
}

// ----------------------------------------------------
// MODES 5 & 6: Hardware-Accelerated OLED QR Engine (ricmoo/QRCode)
// ----------------------------------------------------
inline void renderQRCodeScreen(bool isWifi) {
  String text;
  String title;
  String line1;
  String line2;
  String line3;

  if (isWifi) {
    String ssid = (WiFi.status() == WL_CONNECTED) ? WiFi.SSID() : "LumiOS-Light";
    String pass = (WiFi.status() == WL_CONNECTED) ? "honululu" : "12345678";
    text = "WIFI:T:WPA;S:" + ssid + ";P:" + pass + ";;";
    title = "WI-FI SETUP";
    line1 = "Scan to Join";
    line2 = ssid;
    line3 = (WiFi.status() == WL_CONNECTED) ? "Key: honululu" : "Key: 12345678";
  } else {
    String ipStr = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    text = "http://" + ipStr + "/";
    title = "WEB PORTAL";
    line1 = "Scan to Open";
    line2 = ipStr;
    line3 = "esp32-light.local";
  }

  // Version 3 QR Code (29x29 modules, holds up to 55 alphanumeric chars)
  QRCode qrcode;
  uint8_t qrcodeData[qrcode_getBufferSize(3)];
  qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, text.c_str());

  int scale = 2; // 29 * 2 = 58px high (fits comfortably on 64px display)
  int qrSize = qrcode.size * scale;
  int qrX = 3;
  int qrY = (64 - qrSize) / 2;

  // Draw white quiet-zone background box
  u8g2.setDrawColor(1);
  u8g2.drawBox(qrX - 2, qrY - 2, qrSize + 4, qrSize + 4);

  // Draw black modules
  u8g2.setDrawColor(0);
  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        u8g2.drawBox(qrX + (x * scale), qrY + (y * scale), scale, scale);
      }
    }
  }

  // Right pane info & guidance
  u8g2.setDrawColor(1);
  u8g2.drawRBox(64, 3, 62, 13, 2);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_5x8_tr);
  int tw = u8g2.getStrWidth(title.c_str());
  u8g2.drawStr(64 + (62 - tw) / 2, 12, title.c_str());

  u8g2.setDrawColor(1);
  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(65, 27, line1.c_str());

  u8g2.setFont(u8g2_font_6x10_tr);
  int lw = u8g2.getStrWidth(line2.c_str());
  if (lw > 58) u8g2.setFont(u8g2_font_5x8_tr);
  if (lw > 64) u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.drawStr(65, 40, line2.c_str());

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.drawStr(65, 51, line3.c_str());
  u8g2.drawStr(65, 61, "TOUCH/SEL: Exit");
}

// ====================================================================
// LIVE KARAOKE SYNCED LYRICS TELEPROMPTER (With Smooth Word Wipe)
// ====================================================================
inline void renderLyricsHUD() {
  u8g2.setDrawColor(1);

  // 1. Previous Line (Top, Dim / Compact)
  if (lyricsLinePrev.length() > 0) {
    u8g2.setFont(u8g2_font_5x8_tr);
    int prevW = u8g2.getStrWidth(lyricsLinePrev.c_str());
    int prevX = max(2, (128 - prevW) / 2);
    u8g2.drawStr(prevX, 11, lyricsLinePrev.c_str());
  }

  // 2. Active Singing Line (Center, Prominent, Karaoke Word Wipe)
  String curr = lyricsLineCurr.length() > 0 ? lyricsLineCurr : "♫ ... ♫";
  u8g2.setFont(u8g2_font_helvB08_tr);
  int currW = u8g2.getStrWidth(curr.c_str());
  if (currW > 124) {
    u8g2.setFont(u8g2_font_6x10_tr);
    currW = u8g2.getStrWidth(curr.c_str());
  }
  if (currW > 124) {
    u8g2.setFont(u8g2_font_5x8_tr);
    currW = u8g2.getStrWidth(curr.c_str());
  }
  int currX = max(2, (128 - currW) / 2);
  int currY = 32;

  // Draw base text
  u8g2.drawStr(currX, currY, curr.c_str());

  // Apply smooth Karaoke Word Wipe: XOR invert box moving left-to-right
  if (lyricsWipeProgress > 0.01f) {
    float wipeClamped = constrain(lyricsWipeProgress, 0.0f, 1.0f);
    int fillW = (int)(currW * wipeClamped);
    if (fillW > 0) {
      u8g2.setDrawColor(2); // XOR mode: inverts pixels under box!
      u8g2.drawBox(currX - 2, currY - 11, fillW + 2, 14);
      u8g2.setDrawColor(1); // Restore standard draw color
    }
  }

  // 3. Upcoming Line (Bottom, Dim / Compact)
  if (lyricsLineNext.length() > 0) {
    u8g2.setFont(u8g2_font_5x8_tr);
    int nextW = u8g2.getStrWidth(lyricsLineNext.c_str());
    int nextX = max(2, (128 - nextW) / 2);
    u8g2.drawStr(nextX, 48, lyricsLineNext.c_str());
  }

  // 4. Footer Progress Bar & Song Position
  u8g2.drawHLine(4, 53, 120);
  int barW = 120;
  int progW = 0;
  if (lyricsTrackDurSec > 0) {
    progW = constrain((barW * lyricsTrackPosSec) / lyricsTrackDurSec, 0, barW);
    u8g2.drawBox(4, 56, progW, 3);
    u8g2.drawFrame(4, 56, barW, 3);
  } else {
    // Subtle animated breathing pulse if duration unknown
    int dotX = 4 + (millis() / 25) % 116;
    u8g2.drawBox(dotX, 56, 6, 2);
  }

  // Time stamp on right if space permits
  if (lyricsTrackDurSec > 0) {
    u8g2.setFont(u8g2_font_4x6_tr);
    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d/%02d:%02d",
             lyricsTrackPosSec / 60, lyricsTrackPosSec % 60,
             lyricsTrackDurSec / 60, lyricsTrackDurSec % 60);
    u8g2.drawStr(76, 63, timeBuf);
  }
}

// ====================================================================
// REAL-TIME 128x64 VIDEO & ANIMATION PLAYER
// ====================================================================
inline void renderVideoPlayerHUD() {
  if (oledVideoNewFrame) {
    u8g2.setDrawColor(1);
    // Draw 128x64 1-bit monochrome video bitmap (16 bytes per row * 64 rows = 1024 bytes)
    u8g2.drawBitmap(0, 0, 16, 64, oledVideoBuffer);
  } else {
    // Idle standby screen when waiting for video stream
    u8g2.setDrawColor(1);
    u8g2.drawFrame(0, 0, 128, 64);
    u8g2.drawFrame(2, 2, 124, 60);

    u8g2.setFont(u8g2_font_helvB08_tr);
    u8g2.drawStr(24, 25, "VIDEO STREAM");

    u8g2.setFont(u8g2_font_5x8_tr);
    u8g2.drawStr(14, 40, "Ready in Web Studio");
    u8g2.drawStr(12, 52, "MP4 / WebM / GIF 25fps");
  }
}

inline void setupOLED() {
  if (hwPins.oledSda < 0 || hwPins.oledScl < 0) {
    oledFound = false;
    Serial.println("[OLED] Disabled on C3-Mini.");
    return;
  }
  Wire.begin(hwPins.oledSda, hwPins.oledScl);
  Wire.setTimeOut(500);
  Wire.setClock(400000);
  u8x8_SetPin(u8g2.getU8x8(), U8X8_PIN_I2C_CLOCK, hwPins.oledScl);
  u8x8_SetPin(u8g2.getU8x8(), U8X8_PIN_I2C_DATA, hwPins.oledSda);
  delay(10);
  Wire.beginTransmission(0x3C);
  byte i2cRes = Wire.endTransmission();
  if (i2cRes == 0) {
    oledFound = true;
    u8g2.begin();
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(14, 30, "LumiOS Booting...");
    u8g2.sendBuffer();
    Serial.println("[OLED] SH1106/SSD1306 found at 0x3C. Display Online!");
  } else {
    Wire.beginTransmission(0x3D);
    i2cRes = Wire.endTransmission();
    if (i2cRes == 0) {
      oledFound = true;
      u8g2.begin();
      Serial.println("[OLED] Display found at 0x3D. Display Online!");
    } else {
      oledFound = false;
      Serial.println("[OLED] No display found on SDA/SCL. Bypassed safely.");
    }
  }
}

// ====================================================================
// LUMIOS HORIZONTAL CAROUSEL OS & APPLICATION VIEWS
// ====================================================================

inline void renderStatusBar() {
  ClockTimeData ct = getClockTime();
  u8g2.setFont(u8g2_font_4x6_tr);
  
  // Left: Time (HH:MM)
  u8g2.setCursor(2, 6);
  u8g2.print(ct.timeStr);

  // WiFi status indicator
  u8g2.setCursor(32, 6);
  if (WiFi.status() == WL_CONNECTED) {
    u8g2.print("WIFI");
  } else {
    u8g2.print("DISC");
  }

  // Active BLE profile badge
  u8g2.setCursor(58, 6);
  if (bleMode == BLE_MODE_MEDIA) u8g2.print("[MED]");
  else if (bleMode == BLE_MODE_MOUSE) u8g2.print("[MOU]");
  else u8g2.print("[KEY]");

  // Audio / Sound FX icon
  u8g2.setCursor(84, 6);
  u8g2.print(soundFxEnabled ? "SND" : "MUT");

  // Right: Temperature
  float temp = temperatureRead();
  u8g2.setCursor(106, 6);
  u8g2.print((int)temp);
  u8g2.print("C");

  // Subtle clean 1px hairline dividing line
  u8g2.drawHLine(0, 8, 128);
}

struct AppMeta {
  const char* title;
  const char* sub;
  const char* badge;
};

const AppMeta osApps[NUM_APPS] = {
  { "NOW PLAYING", "Media Player", "MUSIC" },
  { "DESK LIGHTS", "Ambient Strip", "LIGHTS" },
  { "BLE DIAL",    "Mouse & Keys", "BT-HID" },
  { "CLOCK HUD",   "Watch Faces",  "CLOCK" },
  { "SENSOR HUB",  "Desk Monitor", "SENSORS" },
  { "SETTINGS",    "System Config", "CONFIG" },
  { "RETRO ARCADE","4 Mini Games", "GAMES" }
};

inline void renderCarouselHUD() {
  renderStatusBar();

  // 1. Smooth Spring Horizontal Slide Easing
  carouselSlideOffset *= 0.65f;
  if (fabs(carouselSlideOffset) < 0.4f) carouselSlideOffset = 0.0f;
  int offX = (int)carouselSlideOffset;

  int leftIdx = (carouselIndex - 1 + NUM_APPS) % NUM_APPS;
  int rightIdx = (carouselIndex + 1) % NUM_APPS;

  // 2. Ambient Floating Cyberdust Particles in Background Margins
  for (int p = 0; p < 4; p++) {
    int px = ((millis() / (30 + p * 15)) + p * 32) % 128;
    int py = 12 + ((p * 10) + (millis() / 200)) % 40;
    if (px < 24 || px > 104) {
      u8g2.drawPixel(px, py);
    }
  }

  // 3. Left Card Peek (x = -14 .. 26) with Bouncing Chevron
  int lx = -14 + offX;
  u8g2.drawRFrame(lx, 13, 38, 36, 3);
  u8g2.setFont(u8g2_font_4x6_tr);
  int blw = u8g2.getStrWidth(osApps[leftIdx].badge);
  u8g2.setCursor(lx + (38 - blw) / 2, 32);
  u8g2.print(osApps[leftIdx].badge);
  int chevLeftX = 2 + (int)(sin(millis() * 0.008f) * 2.0f);
  u8g2.setCursor(chevLeftX, 32);
  u8g2.print("‹");

  // 4. Right Card Peek (x = 104 .. 144) with Bouncing Chevron
  int rx = 104 + offX;
  u8g2.drawRFrame(rx, 13, 38, 36, 3);
  u8g2.setFont(u8g2_font_4x6_tr);
  int brw = u8g2.getStrWidth(osApps[rightIdx].badge);
  u8g2.setCursor(rx + (38 - brw) / 2, 32);
  u8g2.print(osApps[rightIdx].badge);
  int chevRightX = 122 - (int)(sin(millis() * 0.008f) * 2.0f);
  u8g2.setCursor(chevRightX, 32);
  u8g2.print("›");

  // 5. Center Focused Floating Card (x = 29, width = 70, height = 40)
  int cx = 29 + offX;
  int cy = 11;
  int cw = 70;
  int ch = 40;

  u8g2.setDrawColor(1);
  u8g2.drawRFrame(cx, cy, cw, ch, 4);

  // Floating Bold Typography Header
  u8g2.setFont(u8g2_font_5x7_tr);
  int bw = u8g2.getStrWidth(osApps[carouselIndex].badge);
  u8g2.drawStr(cx + (cw - bw) / 2, cy + 9, osApps[carouselIndex].badge);
  u8g2.drawHLine(cx + 6, cy + 11, cw - 12);

  // ------------------------------------------------------------------
  // 6. PER-APP CUSTOM DYNAMIC ANIMATED SCENE
  // ------------------------------------------------------------------
  switch (carouselIndex) {
    case APP_MUSIC: {
      // Modern Album Art Jacket with Disc Sleeve Peek
      int ax = cx + 4;
      int ay = cy + 15;
      u8g2.drawRFrame(ax, ay, 18, 18, 1);
      u8g2.drawFrame(ax + 2, ay + 2, 14, 14);
      // Album cover musical icon / mountain peak
      u8g2.drawLine(ax + 4, ay + 12, ax + 8, ay + 6);
      u8g2.drawLine(ax + 8, ay + 6, ax + 12, ay + 12);
      u8g2.drawDisc(ax + 13, ay + 5, 1);
      // Disc peek out from jacket
      u8g2.drawCircle(ax + 18, ay + 9, 6);
      u8g2.drawDisc(ax + 18, ay + 9, 2);

      // Title & Live dancing visualizer bars
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 28, cy + 22);
      u8g2.print("NOW PLAY");
      for (int b = 0; b < 4; b++) {
        int vH = 2 + (int)((sin((millis() * 0.015f) + b * 1.2f) + 1.0f) * 4.0f);
        u8g2.drawBox(cx + 28 + (b * 8), cy + 37 - vH, 5, vH);
      }
      break;
    }

    case APP_LIGHTS: {
      // Pulsing radiant lightbulb
      int bx = cx + 13;
      int by = cy + 23;
      u8g2.drawCircle(bx, by, 5);
      u8g2.drawHLine(bx - 2, by + 7, 5);
      u8g2.drawHLine(bx - 1, by + 9, 3);
      int rayLen = 2 + (int)((sin(millis() * 0.01f) + 1.0f) * 1.5f);
      u8g2.drawPixel(bx, by - 6 - rayLen);
      u8g2.drawPixel(bx, by + 10 + rayLen);
      u8g2.drawPixel(bx - 6 - rayLen, by);
      u8g2.drawPixel(bx + 6 + rayLen, by);

      // Title & Flowing neon light wave
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 24, cy + 22);
      u8g2.print("AMBIENT");
      for (int px = 0; px < 38; px += 4) {
        int py = cy + 31 + (int)(sin((millis() * 0.01f) + (px * 0.35f)) * 3.5f);
        u8g2.drawDisc(cx + 25 + px, py, 1);
      }
      break;
    }

    case APP_BLUETOOTH: {
      // Bluetooth antenna with expanding radio rings
      int ax = cx + 13;
      int ay = cy + 25;
      u8g2.drawLine(ax, ay - 6, ax, ay + 6);
      u8g2.drawLine(ax, ay - 6, ax + 4, ay - 2);
      u8g2.drawLine(ax + 4, ay - 2, ax, ay);
      u8g2.drawLine(ax, ay, ax + 4, ay + 2);
      u8g2.drawLine(ax + 4, ay + 2, ax, ay + 6);

      int rRing = 4 + ((millis() / 45) % 8);
      u8g2.drawCircle(ax, ay, rRing);

      // Title & Active profile
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 24, cy + 22);
      u8g2.print("WIRELESS");
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(cx + 24, cy + 32);
      if (bleMode == BLE_MODE_MEDIA) u8g2.print("Media Dial");
      else if (bleMode == BLE_MODE_MOUSE) u8g2.print("Mouse Click");
      else u8g2.print("Hotkeys (C/V)");
      if ((millis() / 250) % 2 == 0) u8g2.drawDisc(cx + 62, cy + 18, 2);
      break;
    }

    case APP_CLOCK: {
      // Miniature analog clock with sweeping second hand
      int clkX = cx + 13;
      int clkY = cy + 25;
      u8g2.drawCircle(clkX, clkY, 8);
      u8g2.drawPixel(clkX, clkY);
      float secAng = (millis() * 0.003f);
      int hx = clkX + (int)(cos(secAng) * 6.0f);
      int hy = clkY + (int)(sin(secAng) * 6.0f);
      u8g2.drawLine(clkX, clkY, hx, hy);

      // Large digital time with blinking colon
      ClockTimeData ct = getClockTime();
      u8g2.setFont(u8g2_font_6x10_tr);
      u8g2.setCursor(cx + 24, cy + 25);
      u8g2.print(ct.timeStr);
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(cx + 24, cy + 35);
      u8g2.print("7 WATCH FACES");
      break;
    }

    case APP_SENSORS: {
      // Rotating Sonar Radar sweep
      int sx = cx + 13;
      int sy = cy + 25;
      u8g2.drawCircle(sx, sy, 8);
      u8g2.drawCircle(sx, sy, 4);
      float radarAng = (millis() * 0.008f);
      int rxLine = sx + (int)(cos(radarAng) * 7.0f);
      int ryLine = sy + (int)(sin(radarAng) * 7.0f);
      u8g2.drawLine(sx, sy, rxLine, ryLine);

      // Live Telemetry Readout
      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 24, cy + 22);
      if (sonarDistanceCm < 250.0f) {
        u8g2.print((int)sonarDistanceCm);
        u8g2.print(" cm");
      } else {
        u8g2.print("-- cm");
      }

      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(cx + 24, cy + 34);
      if (airFaderMode == 1) {
        u8g2.print("AIR-FADER [BRI]");
      } else if (airFaderMode == 2) {
        u8g2.print("AIR-FADER [VOL]");
      } else {
        u8g2.print("SONAR RADAR");
      }
      break;
    }

    case APP_SETTINGS: {
      // Interlocking rotating cogs (gears)
      int g1x = cx + 11;
      int g1y = cy + 22;
      int g2x = cx + 19;
      int g2y = cy + 29;
      u8g2.drawCircle(g1x, g1y, 5);
      u8g2.drawCircle(g2x, g2y, 4);
      float gAng1 = (millis() * 0.004f);
      float gAng2 = -(millis() * 0.005f);
      for (int g = 0; g < 4; g++) {
        float a1 = gAng1 + (g * 1.57f);
        u8g2.drawPixel(g1x + (int)(cos(a1) * 6.5f), g1y + (int)(sin(a1) * 6.5f));
        float a2 = gAng2 + (g * 1.57f);
        u8g2.drawPixel(g2x + (int)(cos(a2) * 5.5f), g2y + (int)(sin(a2) * 5.5f));
      }

      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 25, cy + 22);
      u8g2.print("SERVICES");
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(cx + 25, cy + 33);
      u8g2.print("System Config");
      break;
    }

    case APP_GAMES:
    default: {
      // Retro Gamepad / Arcade Cabinet Icon
      int gx = cx + 5;
      int gy = cy + 18;
      u8g2.drawRFrame(gx, gy, 18, 14, 2);
      // D-Pad
      u8g2.drawBox(gx + 4, gy + 3, 2, 8);
      u8g2.drawBox(gx + 1, gy + 6, 8, 2);
      // Buttons
      u8g2.drawPixel(gx + 13, gy + 4);
      u8g2.drawPixel(gx + 15, gy + 7);
      u8g2.drawPixel(gx + 13, gy + 10);

      u8g2.setFont(u8g2_font_5x7_tr);
      u8g2.setCursor(cx + 26, cy + 22);
      u8g2.print("ARCADE");
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(cx + 26, cy + 32);
      u8g2.print("4 Mini Games");
      break;
    }
  }

  // 7. Sleek Pill Pagination (y = 54)
  int startDotX = 64 - ((NUM_APPS - 1) * 9) / 2;
  for (int i = 0; i < NUM_APPS; i++) {
    int dx = startDotX + (i * 9);
    if (i == carouselIndex) {
      u8g2.drawRBox(dx - 3, 53, 8, 3, 1);
    } else {
      u8g2.drawDisc(dx, 54, 1);
    }
  }

  // 8. Bottom Navigation Hints with Pulsing Prompt
  u8g2.setFont(u8g2_font_4x6_tr);
  if (hwProfile.numNavButtons == 1) {
    int selBreath = ((millis() / 280) % 2 == 0);
    const char* hint = selBreath ? "[ TAP: NEXT • HOLD: OPEN ]" : "[ TAP: NEXT   HOLD: OPEN ]";
    int w = u8g2.getStrWidth(hint);
    u8g2.setCursor(max(0, (128 - w) / 2), 63);
    u8g2.print(hint);
  } else if (hwProfile.numNavButtons == 0) {
    const char* hint = "[ WEB DASHBOARD CONTROL ]";
    int w = u8g2.getStrWidth(hint);
    u8g2.setCursor(max(0, (128 - w) / 2), 63);
    u8g2.print(hint);
  } else {
    u8g2.setCursor(6, 63);
    u8g2.print("◄ L");
    int selBreath = ((millis() / 280) % 2 == 0);
    u8g2.setCursor(38, 63);
    if (selBreath) u8g2.print("[• SELECT •]");
    else u8g2.print("[  SELECT  ]");
    u8g2.setCursor(110, 63);
    u8g2.print("R ►");
  }
}

inline void renderLightsAppHUD() {
  renderStatusBar();

  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.setCursor(4, 20);
  u8g2.print("DESK LIGHTS");

  u8g2.setCursor(92, 20);
  u8g2.print(powerOn ? "[ON]" : "[OFF]");

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.setCursor(4, 32);
  u8g2.print("FX: ");
  u8g2.print(effectNames[currentEffect]);

  // Brightness Bar
  u8g2.drawFrame(4, 37, 120, 8);
  int fillW = map(constrain(brightness, 0, 255), 0, 255, 0, 116);
  if (fillW > 0) u8g2.drawBox(6, 39, fillW, 4);

  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(4, 52);
  u8g2.print("Bri: ");
  u8g2.print(map(brightness, 0, 255, 0, 100));
  u8g2.print("%   Speed: ");
  u8g2.print(effectSpeed);

  u8g2.setFont(u8g2_font_4x6_tr);
  if (hwProfile.numNavButtons == 1) {
    const char* hint = hwProfile.hasTouchButton ? "TAP: Next FX  HOLD: Pwr  TOUCH: Back" : "TAP: Next FX   HOLD: Power";
    int w = u8g2.getStrWidth(hint);
    u8g2.setCursor(max(0, (128 - w) / 2), 63);
    u8g2.print(hint);
  } else {
    u8g2.setCursor(4, 63);
    u8g2.print(hwProfile.hasTouchButton ? "L/R: Change FX   TOUCH: Back" : "L/R: Change FX    HOLD: Exit");
  }
}

inline void renderBluetoothAppHUD() {
  renderStatusBar();

  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.setCursor(4, 20);
  u8g2.print("BLUETOOTH HID");

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.setCursor(4, 31);
  u8g2.print("Status: ");
  u8g2.print(bleKeyboard.isConnected() ? "CONNECTED / READY" : "ADVERTISING...");

  u8g2.setCursor(4, 42);
  u8g2.print("Profile: ");
  if (bleMode == BLE_MODE_MEDIA) u8g2.print("Media Dial");
  else if (bleMode == BLE_MODE_MOUSE) u8g2.print("Wireless Clicker");
  else u8g2.print("Productivity Macros");

  // Dynamic button mapping visual guide
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(4, 53);
  if (bleMode == BLE_MODE_MEDIA) {
    u8g2.print("L: Vol-   SEL: Play/Pause   R: Vol+");
  } else if (bleMode == BLE_MODE_MOUSE) {
    u8g2.print("L: Click   SEL: DblClick   R: Back");
  } else {
    u8g2.print("L: Copy (C)  SEL: MicMute  R: Paste (V)");
  }

  u8g2.setCursor(4, 63);
  u8g2.print(hwProfile.hasTouchButton ? "BLE BTN: Cycle   TOUCH: Home" : "BLE BTN: Cycle    HOLD: Exit");
}

inline void renderSensorsAppHUD() {
  renderStatusBar();

  // App Title Header
  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.setCursor(2, 17);
  u8g2.print("ULTRASONIC RADAR & GESTURES");

  // 1. Animated Circular Radar Dial (x=17, y=38, radius=15)
  int cx = 17;
  int cy = 38;
  u8g2.drawCircle(cx, cy, 15);
  u8g2.drawCircle(cx, cy, 8);
  u8g2.drawPixel(cx, cy);
  u8g2.drawHLine(cx - 15, cy, 31);
  u8g2.drawVLine(cx, cy - 15, 31);

  // Rotating Radar Sweep Hand
  float sweepRad = (millis() * 0.006f);
  int hx = cx + (int)(cos(sweepRad) * 14.0f);
  int hy = cy + (int)(sin(sweepRad) * 14.0f);
  u8g2.drawLine(cx, cy, hx, hy);

  // Blip when target detected
  if (sonarDistanceCm <= 80.0f) {
    float blipDist = constrain(sonarDistanceCm / 80.0f * 13.0f, 3.0f, 14.0f);
    float blipAng = (servoMode == SERVO_MODE_RADAR_SWEEP) ? (servoAngle * 3.14159f / 180.0f) : (3.14159f * 1.5f);
    int bx = cx + (int)(cos(blipAng) * blipDist);
    int by = cy + (int)(sin(blipAng) * blipDist);
    u8g2.drawDisc(bx, by, 2);
  }

  // 2. Right Pane: Distance & Status Readout
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.setCursor(38, 28);
  if (sonarDistanceCm > 250.0f) {
    u8g2.print("DIST: -- cm");
  } else {
    u8g2.print("DIST: ");
    u8g2.print((int)sonarDistanceCm);
    u8g2.print(" cm");
  }

  // Target Status Tag
  u8g2.setFont(u8g2_font_4x6_tr);
  u8g2.setCursor(38, 38);
  if (sonarDistanceCm <= 18.0f) {
    u8g2.print("[HAND DETECTED]");
  } else if (sonarDistanceCm <= (float)presenceDistanceCm) {
    u8g2.print("[DESK OCCUPIED]");
  } else {
    u8g2.print("[STANDBY CLEAR]");
  }

  // Air-Fader & Servo Status Line
  u8g2.setCursor(38, 48);
  const char* airModes[3] = { "OFF", "BRI", "VOL" };
  const char* srvModes[4] = { "VOL", "SWP", "TRK", "MAN" };
  u8g2.printf("AIR:%s  SRV:%s", airModes[airFaderMode], srvModes[servoMode]);

  // Distance range bar
  u8g2.drawFrame(38, 51, 88, 5);
  int barFill = map(constrain((int)sonarDistanceCm, 3, 100), 3, 100, 86, 0);
  if (barFill > 0) u8g2.drawBox(39, 52, barFill, 3);

  // Controls footer hint
  u8g2.setFont(u8g2_font_4x6_tr);
  if (hwProfile.numNavButtons == 1) {
    const char* hint = hwProfile.hasTouchButton ? "TAP: AirFader  HOLD: Servo  TOUCH: Exit" : "TAP: Air  HOLD: Servo";
    int w = u8g2.getStrWidth(hint);
    u8g2.setCursor(max(0, (128 - w) / 2), 63);
    u8g2.print(hint);
  } else {
    u8g2.setCursor(2, 63);
    u8g2.print(hwProfile.hasTouchButton ? "L: AirFader  R: Servo  SEL: Gst  TOUCH: Exit" : "L: AirFader  R: Servo  SEL: Gst  HOLD: Exit");
  }
}

inline void renderSettingsAppHUD() {
  renderStatusBar();

  // ------------------------------------------------------------------
  // ROOT CATEGORY LIST (Hierarchical Folder View)
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_MAIN) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("SETTINGS & OS CATEGORIES");

    const char* catFolders[6] = {
      "[1] CONNECTED DEVICES",
      "[2] OS RUNTIME SERVICES",
      "[3] DISPLAY & THEME",
      "[4] RADAR & AIR-FADER",
      "[5] ONBOARD RGB LED",
      "[6] SYSTEM DIAGNOSTICS"
    };

    for (int i = 0; i < 6; i++) {
      int y = 25 + (i * 6);
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(2, y);
      if (i == settingsSelectIdx) {
        u8g2.print("► 📁 ");
      } else {
        u8g2.print("   📁 ");
      }
      u8g2.print(catFolders[i]);
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Open  TOUCH: Exit" : "TAP: Next Folder   HOLD: Open";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "L/R: Nav   SEL: Open   TOUCH: Exit" : "L/R: Nav   SEL: Open    HOLD: Exit");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 1: CONNECTED DEVICES & SWITCHES (HARDWARE ATTACHMENT)
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_HARDWARE) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 ATTACHED IOT HARDWARE");

    const char* hwLabels[6] = {
      "LED Strip (IO1)",
      "Sonar HC-SR04 (IO2/3)",
      "SG90 Servo (IO12)",
      "Tone Audio (IO14)",
      "Nav Switches",
      "Touch Pad (IO13)"
    };

    int startIdx = (settingsSubIdx >= 5) ? (settingsSubIdx - 4) : 0;
    for (int i = 0; i < 5; i++) {
      int idx = startIdx + i;
      if (idx >= 6) break;
      int y = 26 + (i * 7);

      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(2, y);
      u8g2.print(idx == settingsSubIdx ? "► " : "  ");
      u8g2.print(hwLabels[idx]);
      u8g2.print(": ");

      if (idx == 0) u8g2.print(hwProfile.hasLeds ? "[YES]" : "[NO]");
      else if (idx == 1) u8g2.print(hwProfile.hasSonar ? "[YES]" : "[NO]");
      else if (idx == 2) u8g2.print(hwProfile.hasServo ? "[YES]" : "[NO]");
      else if (idx == 3) u8g2.print(hwProfile.hasSpeaker ? "[YES]" : "[NO]");
      else if (idx == 4) {
        if (hwProfile.numNavButtons == 3) u8g2.print("[3 BTNS]");
        else if (hwProfile.numNavButtons == 1) u8g2.print("[1 BTN]");
        else u8g2.print("[WEB ONLY]");
      }
      else if (idx == 5) u8g2.print(hwProfile.hasTouchButton ? "[YES]" : "[NO]");
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Toggle  TOUCH: Back" : "TAP: Next Item   HOLD: Toggle";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "SEL: Toggle   TOUCH: Back" : "SEL: Toggle    HOLD: Back");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 2: OS RUNTIME SERVICES
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_SERVICES) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 ACTIVE OS SERVICES");

    const char* srvLabels[5] = {
      "Desk LEDs Engine",
      "BLE HID Service",
      "Piezo Sound FX",
      "Sensor Hub Engine",
      "Servo Actuator"
    };

    for (int i = 0; i < 5; i++) {
      int y = 26 + (i * 7);
      u8g2.setFont(u8g2_font_4x6_tr);
      u8g2.setCursor(2, y);
      u8g2.print(i == settingsSubIdx ? "► " : "  ");
      u8g2.print(srvLabels[i]);
      u8g2.print(": ");

      if (i == 0) u8g2.print(serviceLeds ? "ONLINE" : "MUTED");
      else if (i == 1) u8g2.print(serviceBle ? "ONLINE" : "MUTED");
      else if (i == 2) u8g2.print(soundFxEnabled ? "ONLINE" : "MUTED");
      else if (i == 3) u8g2.print(serviceSensors ? "ONLINE" : "MUTED");
      else if (i == 4) u8g2.print(serviceServo ? "ONLINE" : "MUTED");
    }

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Toggle  TOUCH: Back" : "TAP: Next Item   HOLD: Toggle";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "SEL: Toggle   TOUCH: Back" : "SEL: Toggle    HOLD: Back");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 3: DISPLAY SETTINGS
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_DISPLAY) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 DISPLAY & THEME");

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(2, 26);
    u8g2.print(settingsSubIdx == 0 ? "► Contrast Level:   " : "  Contrast Level:   ");
    u8g2.print(oledContrast);

    u8g2.setCursor(2, 34);
    u8g2.print(settingsSubIdx == 1 ? "► Invert Monochrome: " : "  Invert Monochrome: ");
    u8g2.print(oledInverted ? "YES" : "NO");

    u8g2.setCursor(2, 42);
    u8g2.print(settingsSubIdx == 2 ? "► Display Flip 180: " : "  Display Flip 180: ");
    u8g2.print(oledFlipped ? "YES" : "NO");

    u8g2.setCursor(2, 50);
    u8g2.print("  Auto-Dim Timer:    60s [ON]");

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Change  TOUCH: Back" : "TAP: Next Item   HOLD: Change";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "SEL: Change   TOUCH: Back" : "SEL: Change    HOLD: Back");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 4: RADAR PRESENCE & AIR-FADER CONTROLLER
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_RADAR) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 RADAR & AIR-FADER");

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(2, 26);
    u8g2.print(settingsSubIdx == 0 ? "► Radar Radius:        " : "  Radar Radius:        ");
    u8g2.print(presenceDistanceCm);
    u8g2.print(" cm");

    u8g2.setCursor(2, 34);
    u8g2.print(settingsSubIdx == 1 ? "► Air-Fader Mode:      " : "  Air-Fader Mode:      ");
    const char* afStr[3] = { "[OFF - GST]", "[BRIGHTNESS]", "[MEDIA VOL]" };
    u8g2.print(afStr[airFaderMode]);

    u8g2.setCursor(2, 42);
    u8g2.print(settingsSubIdx == 2 ? "► Presence Auto-Wake:  " : "  Presence Auto-Wake:  ");
    u8g2.print(presenceWakeEnabled ? "[ACTIVE]" : "[MUTED]");

    u8g2.setCursor(2, 50);
    u8g2.print(settingsSubIdx == 3 ? "► Anti-Green Filter:   " : "  Anti-Green Filter:   ");
    u8g2.print(map(calibG, 0, 255, 0, 100));
    u8g2.print("%");

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Toggle  TOUCH: Back" : "TAP: Next Item   HOLD: Toggle";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "SEL: Toggle   TOUCH: Back" : "SEL: Toggle    HOLD: Back");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 5: ONBOARD INTERNAL RGB LED CONFIG
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_RGB) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 ONBOARD RGB LED CONFIG");

    // Live micro color swatch box in top right
    u8g2.drawFrame(110, 10, 16, 8);
    u8g2.drawBox(112, 12, 12, 4);

    u8g2.setFont(u8g2_font_4x6_tr);

    // Item 0: Active Mode
    u8g2.setCursor(2, 27);
    u8g2.print(settingsSubIdx == 0 ? "► MODE:  [" : "  MODE:  [");
    u8g2.print(rgbModeNames[rgbInternalMode]);
    u8g2.print("]");

    // Item 1: Brightness
    u8g2.setCursor(2, 36);
    u8g2.print(settingsSubIdx == 1 ? "► BRI:   [" : "  BRI:   [");
    u8g2.print(map(rgbInternalBrightness, 0, 255, 0, 100));
    u8g2.print("%] (");
    u8g2.print(rgbInternalBrightness);
    u8g2.print(")");

    // Item 2: Custom Color
    u8g2.setCursor(2, 45);
    u8g2.print(settingsSubIdx == 2 ? "► COLOR: [ " : "  COLOR: [ ");
    u8g2.print(rgbColorNames[rgbCustomColorIdx]);
    u8g2.print(" ]");

    // Item 3: Hardware Service Engine
    u8g2.setCursor(2, 54);
    u8g2.print(settingsSubIdx == 3 ? "► POWER: [ " : "  POWER: [ ");
    u8g2.print(serviceRgbInternal ? "ONLINE" : "MUTED");
    u8g2.print(" ]");

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Change  TOUCH: Back" : "TAP: Next Item   HOLD: Change";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "L/R: Value  SEL: Next  TOUCH: Back" : "L/R: Value  SEL: Next   HOLD: Back");
    }
    return;
  }

  // ------------------------------------------------------------------
  // SUB-CATEGORY 6: SYSTEM DIAGNOSTICS & REBOOT
  // ------------------------------------------------------------------
  if (settingsCategory == SET_CAT_SYSTEM) {
    u8g2.setFont(u8g2_font_5x7_tr);
    u8g2.setCursor(2, 17);
    u8g2.print("📁 SYSTEM DIAGNOSTICS");

    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(2, 26);
    u8g2.print("IP:   ");
    u8g2.print(WiFi.localIP().toString());

    u8g2.setCursor(2, 34);
    u8g2.print("RAM:  ");
    u8g2.print(ESP.getFreeHeap() / 1024);
    u8g2.print("K Free / PSRAM ");
    u8g2.print(ESP.getFreePsram() / 1024);
    u8g2.print("K");

    u8g2.setCursor(2, 42);
    u8g2.print("Temp: ");
    u8g2.print((int)temperatureRead());
    u8g2.print("C  CPU: ");
    u8g2.print(ESP.getCpuFreqMHz());
    u8g2.print("MHz");

    u8g2.setCursor(2, 49);
    u8g2.print(settingsSubIdx == 0 ? "► [ SHOW WEB QR CODE ]" : "  [ SHOW WEB QR CODE ]");

    u8g2.setCursor(2, 56);
    u8g2.print(settingsSubIdx == 1 ? "► [ TAP TO REBOOT ESP32 ]" : "  [ TAP TO REBOOT ESP32 ]");

    u8g2.setFont(u8g2_font_4x6_tr);
    if (hwProfile.numNavButtons == 1) {
      const char* hint = hwProfile.hasTouchButton ? "TAP: Next  HOLD: Select  TOUCH: Back" : "TAP: Next Item   HOLD: Select";
      int w = u8g2.getStrWidth(hint);
      u8g2.setCursor(max(0, (128 - w) / 2), 63);
      u8g2.print(hint);
    } else {
      u8g2.setCursor(2, 63);
      u8g2.print(hwProfile.hasTouchButton ? "SEL: Select   TOUCH: Back" : "SEL: Select    HOLD: Back");
    }
    return;
  }
}

inline void updateOLED() {
  if (!oledFound || !oledEnabled) return;

  unsigned long oledInterval = isLiveStreaming ? 400 : (osState == OS_STATE_CAROUSEL ? 35 : (oledMode == OLED_MODE_VIDEO ? 35 : (oledMode == OLED_MODE_LYRICS ? 50 : 80)));
  if (millis() - lastOledUpdate < oledInterval) return;
  lastOledUpdate = millis();

  u8g2.clearBuffer();

  if (oledMode == OLED_MODE_QR_WEB) {
    renderQRCodeScreen(false);
  } else if (oledMode == OLED_MODE_QR_WIFI) {
    renderQRCodeScreen(true);
  } else if (osState == OS_STATE_CAROUSEL) {
    renderCarouselHUD();
  } else {
    // OS_STATE_APP
    switch (carouselIndex) {
      case APP_MUSIC:
        renderMusicPlayerHUD();
        break;
      case APP_LIGHTS:
        renderLightsAppHUD();
        break;
      case APP_BLUETOOTH:
        renderBluetoothAppHUD();
        break;
      case APP_CLOCK:
        renderClockTelemetryHUD();
        break;
      case APP_SENSORS:
        renderSensorsAppHUD();
        break;
      case APP_SETTINGS:
        renderSettingsAppHUD();
        break;
      case APP_GAMES:
      default:
        renderGameEngine(u8g2);
        break;
    }
  }

  renderOSD();

  u8g2.sendBuffer();
  lastI2cDone = millis();
}
