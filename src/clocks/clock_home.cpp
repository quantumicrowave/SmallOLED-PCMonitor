/*
 * SmallOLED-PCMonitor - Home Assistant Clock (style 30)
 *
 * Time on top, room temperature and humidity side by side below it, and the
 * date at the bottom. A problem with the connection takes the place of the
 * date. With only one sensor set up its reading fills the middle row.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include <math.h>
#include <string.h>

#define HTIME_Y 2
#define HLABEL_Y 22
#define HVALUE_Y 35
#define HFOOT_Y 56

static void centredText(int cx, int y, const char* s, int size = 1) {
  display.setTextSize(size);
  display.setCursor(cx - (int)strlen(s) * 3 * size, y);
  display.print(s);
}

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

static const char* statusText(HaStatus s) {
  switch (s) {
    case HA_WAITING:       return "Connecting to HA...";
    case HA_NO_CONNECTION: return "Can't reach HA";
    case HA_BAD_TOKEN:     return "HA token rejected";
    case HA_NO_ENTITY:     return "HA entity not found";
    case HA_BAD_REPLY:     return "Bad reply from HA";
    default:               return nullptr;
  }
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

  if (!haConfigured()) {
    centredText(SCREEN_WIDTH / 2, 34, "Home Assistant");
    centredText(SCREEN_WIDTH / 2, 46, "Set it in the web UI");
    return;
  }

  HaData data = getHaData();
  bool show = data.hasData && millis() - data.fetchedAt < HA_STALE_MS;
  bool temp = settings.ha.tempEntity[0], hum = settings.ha.humEntity[0];
  if (temp && hum) {
    drawReading(31, HVALUE_Y, 2, "TEMP", data.temp, show, data.tempUnit);
    drawReading(96, HVALUE_Y, 2, "HUMIDITY", data.humidity, show, '%');
    for (int y = HLABEL_Y; y < HVALUE_Y + 15; y += 2) display.drawPixel(63, y, DISPLAY_WHITE);
  } else if (temp) {
    drawReading(SCREEN_WIDTH / 2, HVALUE_Y - 3, 3, "TEMPERATURE", data.temp, show, data.tempUnit);
  } else {
    drawReading(SCREEN_WIDTH / 2, HVALUE_Y - 3, 3, "HUMIDITY", data.humidity, show, '%');
  }

  const char* problem = statusText(data.status);
  if (problem) {
    centredText(SCREEN_WIDTH / 2, HFOOT_Y, problem);
  } else if (haveTime) {
    char dateStr[12];
    formatDate(dateStr, sizeof(dateStr), timeinfo);
    centredText(SCREEN_WIDTH / 2, HFOOT_Y, dateStr);
  }
}
