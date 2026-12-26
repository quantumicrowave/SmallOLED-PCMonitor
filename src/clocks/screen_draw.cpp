/*
 * SmallOLED-PCMonitor - Drawing helpers shared by the Home Assistant screens
 */

#include "screen_draw.h"

#include "../config/config.h"
#include "../display/display.h"
#include "clock_globals.h"
#include "clocks.h"

#define MARQUEE_PAUSE_MS 1500
#define MARQUEE_PX_PER_S 30
#define MARQUEE_GAP 24

void centredText(int cx, int y, const char* s, int size) {
  display.setTextSize(size);
  display.setCursor(cx - (int)strlen(s) * 3 * size, y);
  display.print(s);
}

void rightText(int right, int y, const char* s, int size) {
  display.setTextSize(size);
  // The empty column after the last letter hangs over the edge
  display.setTextWrap(false);
  display.setCursor(right - (int)strlen(s) * 6 * size + size, y);
  display.print(s);
  display.setTextWrap(true);
}

void drawMarquee(Marquee& m, int y, int width, const char* s, int size) {
  uint32_t hash = 5381;
  for (const char* c = s; *c; c++) hash = hash * 33 + (uint8_t)*c;
  if (hash != m.hash) {
    m.hash = hash;
    m.since = millis();
  }
  display.setTextSize(size);
  int w = (int)strlen(s) * 6 * size - size;
  if (w <= width) {
    display.setCursor(0, y);
    display.print(s);
    return;
  }
  unsigned long loop = w + MARQUEE_GAP;
  unsigned long cycle = MARQUEE_PAUSE_MS + loop * 1000 / MARQUEE_PX_PER_S;
  unsigned long t = (millis() - m.since) % cycle;
  int shift = t < MARQUEE_PAUSE_MS ? 0 : (int)((t - MARQUEE_PAUSE_MS) * MARQUEE_PX_PER_S / 1000);
  display.setTextWrap(false);
  display.setCursor(-shift, y);
  display.print(s);
  display.setCursor(-shift + (int)loop, y);
  display.print(s);
  display.setTextWrap(true);
  display.fillRect(width, y, SCREEN_WIDTH - width, 8 * size, DISPLAY_BLACK);
}

void clockText(char* out, size_t size, const struct tm& t, bool blink) {
  int h, m;
  bool pm;
  formatTimeForDisplay(t.tm_hour, t.tm_min, h, m, pm);
  snprintf(out, size, "%02d%c%02d", h, !blink || shouldShowColon() ? ':' : ' ', m);
}

int drawCornerClock() {
  struct tm t;
  if (!peekLocalTime(&t)) return SCREEN_WIDTH;
  char s[16];
  clockText(s, sizeof(s), t, true);
  rightText(SCREEN_WIDTH, 0, s);
  return SCREEN_WIDTH - 5 * 6;
}

void drawBar(int x, int y, int w, int h, float fraction) {
  if (!(fraction > 0)) fraction = 0;
  if (fraction > 1) fraction = 1;
  display.drawRect(x, y, w, h, DISPLAY_WHITE);
  display.fillRect(x, y, (int)roundf(w * fraction), h, DISPLAY_WHITE);
}
