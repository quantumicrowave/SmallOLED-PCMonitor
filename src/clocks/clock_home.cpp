/*
 * SmallOLED-PCMonitor - Home Assistant room screen (style 30)
 *
 * Time on top, room temperature and humidity side by side below it, and the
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
#define HLABEL_Y 22
#define HVALUE_Y 35
#define HFOOT_Y 56

// Digits in `size`, followed by the unit: a small degree ring and letter, or %
static void drawReading(int cx, int y, int size, const char* label, const HaReading& r,
                        bool show, char unit) {
  centredText(cx, HLABEL_Y, label);
  if (!show || !r.valid) {
    centredText(cx, y, "--", size);
    return;
  }
  bool percent = unit == '%';
  char buf[16];
  snprintf(buf, sizeof(buf), percent ? "%.0f" : "%.1f", r.value);
  // Half the panel holds four characters: drop the decimal of 100.4 and -10.5
  if (strlen(buf) > 4) snprintf(buf, sizeof(buf), "%.0f", r.value);
  if (strlen(buf) > 4) strcpy(buf, "--");
  if (!strcmp(buf, "-0")) strcpy(buf, "0");

  int digits = strlen(buf) * 6 * size - size;  // without the gap after the last one
  int suffix = percent ? 7 : 12;
  int x = cx - (digits + suffix) / 2;
  display.setTextSize(size);
  display.setCursor(x, y);
  display.print(buf);

  x += digits + 2;
  display.setTextSize(1);
  if (!percent) {
    display.drawCircle(x + 1, y + 1, 1, DISPLAY_WHITE);
    x += 5;
  }
  display.setCursor(x, y);
  display.print(unit);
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
    walkerCoin(w, xs[stop] + 22, HVALUE_Y - 2);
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

  static Walker walker;
  static Shown shown[2];
  int liftTemp = 0, liftHum = 0;
  bool visit = false;
  if (settings.marioScreens && show && haveTime && !problem) {
    HaReading now[2];
    int xs[2], count = 0;
    if (temp) { now[count] = data.temp; xs[count++] = hum ? 31 : SCREEN_WIDTH / 2; }
    if (hum) { now[count] = data.humidity; xs[count++] = temp ? 96 : SCREEN_WIDTH / 2; }
    visit = updateVisit(walker, shown, now, xs, count, timeinfo.tm_min);
    if (temp) { data.temp = shown[0].reading; liftTemp = (int)shown[0].lift; }
    if (hum) { data.humidity = shown[count - 1].reading; liftHum = (int)shown[count - 1].lift; }
  }

  if (temp && hum) {
    drawReading(31, HVALUE_Y + liftTemp, 2, "TEMP", data.temp, show, data.tempUnit);
    drawReading(96, HVALUE_Y + liftHum, 2, "HUMIDITY", data.humidity, show, '%');
    for (int y = HLABEL_Y; y < HVALUE_Y + 15; y += 2) display.drawPixel(63, y, DISPLAY_WHITE);
  } else if (temp) {
    drawReading(SCREEN_WIDTH / 2, HVALUE_Y - 3 + liftTemp, 3, "TEMPERATURE", data.temp, show, data.tempUnit);
  } else {
    drawReading(SCREEN_WIDTH / 2, HVALUE_Y - 3 + liftHum, 3, "HUMIDITY", data.humidity, show, '%');
  }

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
