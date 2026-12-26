/*
 * SmallOLED-PCMonitor - Home Assistant room screen (style 30)
 *
 * Time and date in a line at the top, the temperature in large digits below it
 * and the humidity in smaller ones beside it. With only one sensor set up its
 * reading takes the middle. A problem with the connection takes turns with the
 * top line.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"
#include <math.h>
#include <string.h>

#define VALUE_Y 22
#define VALUE_SIZE 4      // 28 pixels tall
#define HUMIDITY_SIZE 2   // 14 pixels, standing on the same line
#define HUMIDITY_Y (VALUE_Y + 7 * (VALUE_SIZE - HUMIDITY_SIZE))

struct Figure {
  char text[12];
  int size;
  int width;
};

static Figure makeFigure(int size, const HaReading& r, bool show, bool decimal) {
  Figure f = {"--", size, 0};
  if (show && r.valid && fabsf(r.value) < 1000) {
    snprintf(f.text, sizeof(f.text), decimal ? "%.1f" : "%.0f", r.value);
    // 100.4 and -10.5 are too wide with their decimal
    if (strlen(f.text) > 4) snprintf(f.text, sizeof(f.text), "%.0f", r.value);
    if (!strcmp(f.text, "-0")) strcpy(f.text, "0");
  }
  f.width = bigNumberWidth(f.text, size);
  return f;
}

static bool hasValue(const Figure& f) { return strcmp(f.text, "--") != 0; }

#define DEGREE_W 12  // ring and letter, with the space before them
#define PERCENT_W 7

static void drawDegree(int x, int y, char unit) {
  display.drawCircle(x + 3, y + 1, 1, DISPLAY_WHITE);
  display.setTextSize(1);
  display.setCursor(x + 7, y);
  display.print(unit);
}

static void drawPercent(int x, int y) {
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(x + 2, y);
  display.print('%');
  display.setTextWrap(true);
}

static void drawDroplet(int x, int y) {
  static const uint8_t ROWS[] = {0x10, 0x10, 0x38, 0x38, 0x7C, 0x7C, 0xDE, 0xDE, 0xEE, 0x7C, 0x38};
  display.drawBitmap(x, y, ROWS, 7, sizeof(ROWS), DISPLAY_WHITE);
}

// Time on the left, the date in the format of the clock settings on the right
static void drawTopLine(const char* problem) {
  if (problem && (millis() / 4000) % 2 == 0) {
    centredText(SCREEN_WIDTH / 2, 2, problem);
  } else {
    int x = 1;
    if (!wifiConnected) {
      drawNoWiFiIcon(0, 1);
      x = 12;
    }
    struct tm t;
    display.setTextSize(1);
    display.setCursor(x, 2);
    if (getTimeWithTimeout(&t)) {
      char text[16];
      clockText(text, sizeof(text), t, true);
      display.print(text);
      drawMeridiemIndicator(x + 33, 2, t.tm_hour >= 12);
      formatDate(text, sizeof(text), t);
      rightText(SCREEN_WIDTH - 1, 2, text);
    } else {
      display.print(!ntpSynced ? "Syncing time..." : "Time Error");
    }
  }
  drawTopRule();
}

void displayClockWithHomeAssistant() {
  display.setTextColor(DISPLAY_WHITE);
  if (!haRoomConfigured()) {
    drawTopLine(nullptr);
    centredText(SCREEN_WIDTH / 2, 28, "Home Assistant");
    centredText(SCREEN_WIDTH / 2, 42, "Set it in the web UI");
    return;
  }

  HaData data = getHaData();
  bool show = data.hasData && millis() - data.fetchedAt < HA_STALE_MS;
  drawTopLine(haStatusText(data.status));

  bool temp = settings.ha.tempEntity[0], hum = settings.ha.humEntity[0];

  if (!temp) {
    Figure f = makeFigure(VALUE_SIZE, data.humidity, show, false);
    int x = (SCREEN_WIDTH - f.width - PERCENT_W - 12) / 2;
    drawDroplet(x, VALUE_Y + 9);
    drawBigNumber(x + 12, VALUE_Y, f.text, f.size);
    if (hasValue(f)) drawPercent(x + 12 + f.width, VALUE_Y);
    return;
  }

  Figure t = makeFigure(VALUE_SIZE, data.temp, show, true);
  if (!hum) {
    int x = (SCREEN_WIDTH - t.width - DEGREE_W) / 2;
    drawBigNumber(x, VALUE_Y, t.text, t.size);
    if (hasValue(t)) drawDegree(x + t.width, VALUE_Y, data.tempUnit);
    return;
  }

  Figure h = makeFigure(HUMIDITY_SIZE, data.humidity, show, false);
  int xh = SCREEN_WIDTH - 2 - PERCENT_W - h.width;
  if (2 + t.width + DEGREE_W + 1 > xh) t = makeFigure(VALUE_SIZE, data.temp, show, false);
  drawBigNumber(2, VALUE_Y, t.text, t.size);
  if (hasValue(t)) drawDegree(2 + t.width, VALUE_Y, data.tempUnit);

  drawDroplet(xh + (h.width - 5) / 2, VALUE_Y);
  drawBigNumber(xh, HUMIDITY_Y, h.text, h.size);
  if (hasValue(h)) drawPercent(xh + h.width, HUMIDITY_Y);
}
