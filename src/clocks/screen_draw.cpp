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

void drawCornerClock() {
  struct tm t;
  if (!peekLocalTime(&t)) return;
  char s[16];
  clockText(s, sizeof(s), t, true);
  rightText(SCREEN_WIDTH - 1, 2, s);
}

void drawTopRule() { display.drawFastHLine(0, 12, SCREEN_WIDTH, DISPLAY_WHITE); }

// Advance of one character: five columns and a gap, the point two and a gap
static int bigAdvance(char c, int size) { return (c == '.' ? 3 : 6) * size; }

int bigNumberWidth(const char* s, int size) {
  int w = -size;
  for (; *s; s++) w += bigAdvance(*s, size);
  return w;
}

int drawBigNumber(int x, int y, const char* s, int size) {
  display.setTextSize(size);
  display.setTextWrap(false);
  for (; *s; s++) {
    if (*s == '.') {
      display.fillRect(x, y + 5 * size, 2 * size, 2 * size, DISPLAY_WHITE);
    } else {
      display.setCursor(x, y);
      display.print(*s);
    }
    x += bigAdvance(*s, size);
  }
  display.setTextWrap(true);
  return x - size;
}

void drawBlocks(int y, int h, float fraction) {
  const int count = 21, pitch = 6;
  for (int i = 0; i < count; i++) {
    int x = 1 + i * pitch;
    if ((i + 0.5f) / count < fraction) display.fillRect(x, y, pitch - 1, h, DISPLAY_WHITE);
    else display.drawPixel(x + 2, y + h / 2, DISPLAY_WHITE);
  }
}

void drawBar(int x, int y, int w, int h, float fraction) {
  if (!(fraction > 0)) fraction = 0;
  if (fraction > 1) fraction = 1;
  display.drawRect(x, y, w, h, DISPLAY_WHITE);
  display.fillRect(x, y, (int)roundf(w * fraction), h, DISPLAY_WHITE);
}
