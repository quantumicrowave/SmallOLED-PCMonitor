/*
 * SmallOLED-PCMonitor - Home Assistant room screen (style 30)
 *
 * Time on top, room temperature and humidity in large digits below it, and the
 * date at the bottom. A problem with the connection takes the place of the
 * date. With only one sensor set up its reading fills the middle row.
 *
 * With the Mario theme new readings do not just appear: the character walks in
 * every minute, or as soon as a value changes, and knocks them into place.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"
#include "walker.h"
#include <math.h>
#include <string.h>

#define HTIME_Y 2
#define HVALUE_Y 21
#define HVALUE_H 4      // vertical text size: 28 pixels tall
#define HFOOT_Y 56

// A value ready to draw: digits in text size `sx`, then a small unit
struct Figure {
  char text[8];
  int sx;
  char unit;   // 'C', 'F' or '%'; 0 while there is no value
  int width;
};

// The decimal point takes half a digit, which is what lets both values fit
static int glyphWidth(char c, int sx) { return (c == '.' ? 3 : 6) * sx; }

static Figure makeFigure(const HaReading& r, bool show, char unit, int sx, bool decimal) {
  Figure f = {"--", sx, 0, 0};
  if (show && r.valid) {
    char buf[16];
    snprintf(buf, sizeof(buf), decimal ? "%.1f" : "%.0f", r.value);
    // 100.4 and -10.5 are too wide with their decimal
    if (strlen(buf) > 4) snprintf(buf, sizeof(buf), "%.0f", r.value);
    if (strlen(buf) <= 4) {
      strcpy(f.text, strcmp(buf, "-0") ? buf : "0");
      f.unit = unit;
    }
  }
  for (const char* c = f.text; *c; c++) f.width += glyphWidth(*c, sx);
  f.width -= sx;  // the gap after the last digit
  if (f.unit) f.width += f.unit == '%' ? 7 : 12;
  return f;
}

static void drawFigure(int x, int y, const Figure& f) {
  display.setTextSize(f.sx, HVALUE_H);
  for (const char* c = f.text; *c; c++) {
    if (*c == '.') {
      display.fillRect(x, y + 5 * HVALUE_H, 2 * f.sx, 2 * HVALUE_H, DISPLAY_WHITE);
    } else {
      display.setCursor(x, y);
      display.print(*c);
    }
    x += glyphWidth(*c, f.sx);
  }
  if (!f.unit) return;
  x += 2 - f.sx;
  display.setTextSize(1);
  if (f.unit != '%') {
    display.drawCircle(x + 1, y + 1, 1, DISPLAY_WHITE);
    x += 5;
  }
  display.setCursor(x, y);
  display.print(f.unit);
}

// ---------- Mario theme ----------

struct Shown {
  HaReading reading;
  float lift;       // how far the value has been knocked up
  float speed;
};

static bool differs(const HaReading& a, const HaReading& b) {
  return a.valid != b.valid || (a.valid && fabsf(a.value - b.value) >= 0.05f);
}

// Runs one visit at a time: walk to each value, hit it from below, walk off.
// `shown` holds what the panel displays until then. Returns true during a visit.
static bool updateVisit(Walker& w, Shown* shown, const HaReading* now, const int* xs, int count,
                        int minute) {
  static int stop = -1;  // -1: nobody here, count: walking off
  static int lastMinute = -1;
  static unsigned long lastDrawn = 0;

  // Coming from another screen: start with the current values in place
  if (millis() - lastDrawn > 2000) {
    for (int i = 0; i < count; i++) shown[i] = {now[i], 0, 0};
    stop = -1;
    lastMinute = minute;
  }
  lastDrawn = millis();

  if (stop < 0) {
    bool changed = minute != lastMinute;
    for (int i = 0; i < count; i++) {
      // The first reading and a lost sensor are not worth waiting for
      if (shown[i].reading.valid != now[i].valid) shown[i].reading = now[i];
      changed |= differs(shown[i].reading, now[i]);
    }
    if (!changed) return false;
    lastMinute = minute;
    w = Walker();
    stop = 0;
  }

  for (int i = 0; i < count; i++) {
    if (shown[i].lift == 0 && shown[i].speed == 0) continue;
    shown[i].lift += shown[i].speed;
    shown[i].speed += 0.35f;
    if (shown[i].lift >= 0) shown[i].lift = shown[i].speed = 0;
  }

  if (stop >= count) {
    walkerUpdate(w, SCREEN_WIDTH + 14, false);
    if (walkerAt(w, SCREEN_WIDTH + 14)) stop = -1;
    return true;
  }
  static bool hit = false;
  bool wasAirborne = w.airborne;
  walkerUpdate(w, xs[stop], false);
  if (!w.airborne && !wasAirborne && walkerAt(w, xs[stop])) {
    walkerHop(w);
    hit = false;
  } else if (w.airborne && !hit && w.hopSpeed >= -0.5f) {
    hit = true;
    shown[stop].reading = now[stop];
    shown[stop].speed = -1.6f;
    walkerCoin(w, xs[stop] + 9, SCREEN_HEIGHT - 9);
  } else if (!w.airborne && wasAirborne) {
    if (!hit) shown[stop].reading = now[stop];
    stop++;
  }
  return true;
}

void displayClockWithHomeAssistant() {
  display.setTextColor(DISPLAY_WHITE);
  struct tm timeinfo;
  bool haveTime = getTimeWithTimeout(&timeinfo);

  if (haveTime) {
    int displayHour, displayMin;
    bool isPM;
    formatTimeForDisplay(timeinfo.tm_hour, timeinfo.tm_min, displayHour, displayMin, isPM);
    char timeStr[16];
    snprintf(timeStr, sizeof(timeStr), "%02d%c%02d", displayHour, shouldShowColon() ? ':' : ' ',
             displayMin);
    centredText(SCREEN_WIDTH / 2, HTIME_Y, timeStr, 2);
    drawMeridiemIndicator(112, HTIME_Y + 4, isPM);
  } else {
    centredText(SCREEN_WIDTH / 2, HTIME_Y + 4, !ntpSynced ? "Syncing time..." : "Time Error");
  }
  if (!wifiConnected) drawNoWiFiIcon(0, 0);

  if (!haRoomConfigured()) {
    centredText(SCREEN_WIDTH / 2, 34, "Home Assistant");
    centredText(SCREEN_WIDTH / 2, 46, "Set it in the web UI");
    return;
  }

  HaData data = getHaData();
  bool show = data.hasData && millis() - data.fetchedAt < HA_STALE_MS;
  bool temp = settings.ha.tempEntity[0], hum = settings.ha.humEntity[0];
  const char* problem = haStatusText(data.status);

  // Both values share the row, with the free space spread around them
  Figure ft = {}, fh = {};
  int xt = 0, xh = 0;
  auto layout = [&]() {
    int sx = temp && hum ? 3 : 4;
    ft = makeFigure(data.temp, show, data.tempUnit, sx, true);
    fh = makeFigure(data.humidity, show, '%', sx, false);
    if (!hum) { xt = (SCREEN_WIDTH - ft.width) / 2; return; }
    if (!temp) { xh = (SCREEN_WIDTH - fh.width) / 2; return; }
    if (ft.width + fh.width > SCREEN_WIDTH - 6)
      ft = makeFigure(data.temp, show, data.tempUnit, sx, false);
    int space = (SCREEN_WIDTH - ft.width - fh.width) / 4;
    xt = space;
    xh = SCREEN_WIDTH - space - fh.width;
  };
  layout();

  static Walker walker;
  static Shown shown[2];
  int liftTemp = 0, liftHum = 0;
  bool visit = false;
  if (settings.marioScreens && show && haveTime && !problem) {
    HaReading now[2];
    int xs[2], count = 0;
    if (temp) { now[count] = data.temp; xs[count++] = xt + ft.width / 2; }
    if (hum) { now[count] = data.humidity; xs[count++] = xh + fh.width / 2; }
    visit = updateVisit(walker, shown, now, xs, count, timeinfo.tm_min);
    if (temp) { data.temp = shown[0].reading; liftTemp = (int)shown[0].lift; }
    if (hum) { data.humidity = shown[count - 1].reading; liftHum = (int)shown[count - 1].lift; }
    layout();
  }

  if (temp) drawFigure(xt, HVALUE_Y + liftTemp, ft);
  if (hum) drawFigure(xh, HVALUE_Y + liftHum, fh);

  if (visit) {
    walkerDraw(walker, SCREEN_HEIGHT);
  } else if (problem) {
    centredText(SCREEN_WIDTH / 2, HFOOT_Y, problem);
  } else if (haveTime) {
    char dateStr[12];
    formatDate(dateStr, sizeof(dateStr), timeinfo);
    centredText(SCREEN_WIDTH / 2, HFOOT_Y, dateStr);
  }
}
