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
#include "../fonts/barlow_digits.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"
#include <math.h>
#include <string.h>

#define RULE_Y 12
#define BASELINE_Y 55  // of both numbers

// A number in one of the Barlow fonts
struct Figure {
  const GFXfont* font;
  char text[12];
  int width;
};

static Figure makeFigure(const GFXfont* font, const HaReading& r, bool show, bool decimal) {
  Figure f = {font, "--", 0};
  if (show && r.valid && fabsf(r.value) < 1000) {
    snprintf(f.text, sizeof(f.text), decimal ? "%.1f" : "%.0f", r.value);
    // 100.4 and -10.5 are too wide with their decimal
    if (strlen(f.text) > 4) snprintf(f.text, sizeof(f.text), "%.0f", r.value);
    if (!strcmp(f.text, "-0")) strcpy(f.text, "0");
  }
  for (const char* c = f.text; *c; c++) f.width += font->glyph[*c - font->first].xAdvance;
  return f;
}

static bool hasValue(const Figure& f) { return strcmp(f.text, "--") != 0; }

static void drawFigure(int x, const Figure& f) {
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setFont(f.font);
  display.setCursor(x, BASELINE_Y);
  display.print(f.text);
  display.setFont(nullptr);
  display.setTextWrap(true);
}

#define DEGREE_W 12  // ring and letter, with the space before them
#define PERCENT_W 6

static void drawDegree(int x, int y, char unit) {
  display.drawCircle(x + 2, y + 1, 1, DISPLAY_WHITE);
  display.setTextSize(1);
  display.setCursor(x + 7, y);
  display.print(unit);
}

static void drawPercent(int x, int y) {
  display.setTextSize(1);
  display.setTextWrap(false);
  display.setCursor(x + 1, y);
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
  display.drawFastHLine(0, RULE_Y, SCREEN_WIDTH, DISPLAY_WHITE);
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
  const int bigTop = BASELINE_Y - 34;

  if (!temp) {
    Figure f = makeFigure(&BarlowDigits34, data.humidity, show, false);
    int x = (SCREEN_WIDTH - f.width - PERCENT_W - 12) / 2;
    drawDroplet(x, bigTop + 12);
    drawFigure(x + 12, f);
    if (hasValue(f)) drawPercent(x + 12 + f.width, bigTop);
    return;
  }

  Figure t = makeFigure(&BarlowDigits34, data.temp, show, true);
  if (!hum) {
    int x = (SCREEN_WIDTH - t.width - DEGREE_W) / 2;
    drawFigure(x, t);
    if (hasValue(t)) drawDegree(x + t.width, bigTop, data.tempUnit);
    return;
  }

  Figure h = makeFigure(&BarlowDigits18, data.humidity, show, false);
  int xh = SCREEN_WIDTH - 2 - PERCENT_W - h.width;
  if (2 + t.width + DEGREE_W + 3 > xh) t = makeFigure(&BarlowDigits34, data.temp, show, false);
  drawFigure(2, t);
  if (hasValue(t)) drawDegree(2 + t.width, bigTop, data.tempUnit);

  drawDroplet(xh + (h.width - 5) / 2, BASELINE_Y - 34);
  drawFigure(xh, h);
  if (hasValue(h)) drawPercent(xh + h.width, BASELINE_Y - 18);
}
