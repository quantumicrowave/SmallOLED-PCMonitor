/*
 * SmallOLED-PCMonitor - Room temperature and humidity inside the clock styles
 */

#include "room_reading.h"

#include <math.h>
#include <string.h>

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"

// ---------- Texts ----------

// At most five characters: -10.5 and 100.4 lose their decimal
static void tempText(char* out, size_t size, float value) {
  snprintf(out, size, "%.1f", value);
  if (strlen(out) > 4) snprintf(out, size, "%.0f", value);
  if (!strncmp(out, "-0", 2) && !atof(out)) memmove(out, out + 1, strlen(out));
  strcat(out, DEGREE);
}

bool roomReading(uint8_t style, RoomReading& r) {
  if (style > 31 || !(settings.readingStyles >> style & 1) || !haRoomConfigured()) return false;
  HaData d = getHaData();
  if (!d.hasData || millis() - d.fetchedAt > HA_STALE_MS) return false;

  r = {};
  r.unit = d.tempUnit == 'F' ? 'F' : 'C';
  if (d.temp.valid && fabsf(d.temp.value) < 1000) {
    r.temp = d.temp.value;
    char s[12];
    tempText(s, sizeof(s), r.temp);
    snprintf(r.tempText, sizeof(r.tempText), "%s", s);
  }
  if (d.humidity.valid && d.humidity.value >= 0 && d.humidity.value < 100.5f) {
    r.humidity = d.humidity.value;
    snprintf(r.humText, sizeof(r.humText), "%.0f%%", r.humidity);
  }
  if (!r.tempText[0] && !r.humText[0]) return false;

  if (r.tempText[0] && r.humText[0]) {
    char s[16];
    snprintf(s, sizeof(s), "%s%c %s", r.tempText, r.unit, r.humText);
    if (strlen(s) > ROW_CHARS) snprintf(s, sizeof(s), "%.0f" DEGREE "%c %s", r.temp, r.unit, r.humText);
    snprintf(r.line, sizeof(r.line), "%s", s);
  } else if (r.tempText[0]) {
    snprintf(r.line, sizeof(r.line), "%s%c", r.tempText, r.unit);
  } else {
    snprintf(r.line, sizeof(r.line), "%s", r.humText);
  }
  return true;
}

void countedLine(const RoomReading& r, float fraction, char out[12]) {
  if (fraction >= 1) {
    strcpy(out, r.line);
    return;
  }
  // The numbers in the line, one after the other, keep their width
  const char* p = r.line;
  char* o = out;
  bool temp = r.tempText[0];
  while (*p) {
    size_t digits = strspn(p, "-0123456789.");
    if (!digits) {
      *o++ = *p++;
      continue;
    }
    char s[24];
    int decimals = memchr(p, '.', digits) ? 1 : 0;
    snprintf(s, sizeof(s), "%*.*f", (int)digits, decimals, (temp ? r.temp : r.humidity) * fraction);
    memcpy(o, s, digits);
    o += digits;
    p += digits;
    temp = false;
  }
  *o = '\0';
}

// ---------- The row ----------

static int rowX(const char* s) { return (SCREEN_WIDTH - (int)strlen(s) * 6) / 2; }

void drawRow(const char* s, int y) {
  display.setTextSize(1);
  display.setCursor(rowX(s), y);
  display.print(s);
}

bool readingsTurn(const struct tm& t) { return (t.tm_sec + 4) % 60 < 30; }

// The lit pixels of a text, one byte per column. Uses the row as scratch space.
struct RowPixels {
  uint8_t column[ROW_CHARS * 6];
  int x, width;
};

static void readRow(RowPixels& p, const char* s, int y) {
  p.x = rowX(s);
  p.width = min((int)strlen(s), ROW_CHARS) * 6;
  drawRow(s, y);
  for (int c = 0; c < p.width; c++) {
    p.column[c] = 0;
    for (int r = 0; r < 8; r++) p.column[c] |= (display.getPixel(p.x + c, y + r) ? 1 : 0) << r;
  }
  display.fillRect(p.x, y, p.width, 8, DISPLAY_BLACK);
}

// The same for a pixel on every frame, so that nothing has to be stored for it
static uint32_t pixelHash(int c, int r) {
  uint32_t h = (uint32_t)c * 73856093u ^ (uint32_t)r * 19349663u;
  h = (h ^ (h >> 13)) * 0x5bd1e995u;
  return h ^ (h >> 15);
}

static void plot(int x, int y) {
  if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) display.drawPixel(x, y, DISPLAY_WHITE);
}

// Milliseconds into the change from one text to the next, or -1 with `s` as it is
static long rowProgress(RowChange& row, const char* s, long duration) {
  if (!row.shown[0]) snprintf(row.shown, sizeof(row.shown), "%s", s);
  if (!row.running) {
    if (!strcmp(row.shown, s)) return -1;
    snprintf(row.next, sizeof(row.next), "%s", s);
    row.since = millis();
    row.running = true;
  }
  long t = millis() - row.since;
  if (t < duration) return t;
  strcpy(row.shown, row.next);
  row.running = false;
  return -1;
}

#define BLINK_MS 480
#define DOT_ROW_MS 230       // each row of dots starts to land this much after the one below
#define DOT_DROP 14          // pixels
#define DOT_PX_PER_MS 0.032f

void drawRowFalling(RowChange& row, const char* s, int y) {
  long t = rowProgress(row, s, BLINK_MS + 7 * DOT_ROW_MS + (long)(DOT_DROP / DOT_PX_PER_MS));
  if (t < 0) {
    drawRow(row.shown, y);
    return;
  }
  if (t < BLINK_MS) {
    if ((t / 80) % 2 == 0) drawRow(row.shown, y);
    return;
  }
  RowPixels p;
  readRow(p, row.next, y);
  for (int c = 0; c < p.width; c++) {
    for (int r = 0; r < 8; r++) {
      if (!(p.column[c] >> r & 1)) continue;
      long fallen = t - BLINK_MS - (7 - r) * DOT_ROW_MS * 7 / 8 - pixelHash(c, r) % DOT_ROW_MS;
      if (fallen < 0) continue;
      float up = DOT_DROP - fallen * DOT_PX_PER_MS;
      plot(p.x + c, y + r - (up > 0 ? (int)up : 0));
    }
  }
}

#define SCATTER_MS 1500
#define GATHER_AT_MS 1000    // while the last of the old text is still drifting
#define GATHER_MS 1500

bool drawRowScattering(RowChange& row, const char* s, int y) {
  bool wasRunning = row.running;
  long t = rowProgress(row, s, GATHER_AT_MS + GATHER_MS);
  if (t < 0) {
    drawRow(row.shown, y);
    return false;
  }
  // Both are read before either is drawn
  RowPixels from, to;
  readRow(from, row.shown, y);
  readRow(to, row.next, y);
  for (int c = 0; c < from.width && t < SCATTER_MS; c++) {
    for (int r = 0; r < 8; r++) {
      uint32_t h = pixelHash(c, r);
      if (!(from.column[c] >> r & 1) || (long)(h % SCATTER_MS) < t) continue;
      float vx = (c - from.width / 2) * 0.5f + (h >> 12) % 15 - 7;  // px/s
      float vy = (h >> 17) % 18 - 7.0f;
      plot(from.x + c + (int)(vx * t / 1000), y + r + (int)(vy * t / 1000));
    }
  }
  if (t >= GATHER_AT_MS) {
    float away = 1.0f - (t - GATHER_AT_MS) / (float)GATHER_MS;
    away *= away;
    for (int c = 0; c < to.width; c++) {
      for (int r = 0; r < 8; r++) {
        if (!(to.column[c] >> r & 1)) continue;
        uint32_t h = pixelHash(c + 97, r);
        plot(to.x + c + (int)(((int)(h % 69) - 34) * away), y + r + (int)(((int)(h >> 9) % 27 - 4) * away));
      }
    }
  }
  return !wasRunning;
}
