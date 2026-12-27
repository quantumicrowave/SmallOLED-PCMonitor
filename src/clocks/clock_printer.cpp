/*
 * SmallOLED-PCMonitor - 3D printer screen (style 31)
 *
 * The time left of a Bambu Lab print in large digits, the percentage and
 * the finishing time beside it and the progress as a bar. The top line has the
 * name of the job, taking turns with whatever else the printer is busy with.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"

#define TOP_W 93       // of the top line, up to the clock
#define NUMBER_Y 20
#define NUMBER_H 28
#define BAR_Y 56
#define ALERT_FLASH_MS (5 * 60000UL)  // after that the strip stays lit

// Pausing and failing are what one wants to notice from across the room
static void drawAlert(const char* s, bool flash) {
  static Marquee m;
  drawMarquee(m, 2, TOP_W, s);
  if (flash && (millis() / 600) % 2) return;
  for (int y = 0; y < 12; y++)
    for (int x = 0; x < TOP_W + 2; x++)
      display.drawPixel(x, y, display.getPixel(x, y) ? DISPLAY_BLACK : DISPLAY_WHITE);
}

// A small letter at the foot of the digits
static int drawUnit(int x, char c) {
  display.setTextSize(1);
  display.setCursor(x + 2, NUMBER_Y + NUMBER_H - 7);
  display.print(c);
  return x + 9;
}

static void drawTimeLeft(float minutes) {
  int m = (int)ceilf(minutes);
  if (m > 99 * 60) m = 99 * 60;
  char s[8];
  int x = 1;
  // From ten hours on there is a digit more to fit
  int size = m >= 600 ? 3 : 4;
  int y = NUMBER_Y + NUMBER_H - 7 * size;
  if (m >= 60) {
    snprintf(s, sizeof(s), "%d", m / 60);
    x = drawUnit(drawBigNumber(x, y, s, size), 'h');
    snprintf(s, sizeof(s), "%02d", m % 60);
  } else {
    snprintf(s, sizeof(s), "%d", m);
  }
  drawUnit(drawBigNumber(x, y, s, size), 'm');
}

static void drawMessage(const char* title, const char* text, int size, const char* below) {
  display.setTextSize(1);
  display.setCursor(1, 2);
  display.print(title);
  drawCornerClock();
  centredText(SCREEN_WIDTH / 2, below ? 25 : 32, text, size);
  if (below) centredText(SCREEN_WIDTH / 2, 50, below);
}

void displayPrinterScreen() {
  display.setTextColor(DISPLAY_WHITE);
  HaPrinter p = getHaPrinter();
  bool fresh = p.hasData && millis() - p.fetchedAt < HA_STALE_MS;

  if (!haPrinterConfigured() || !fresh || p.status == HA_NO_ENTITY) {
    const char* why = haPrinterConfigured() ? haStatusText(p.status) : "Set it in the web UI";
    drawMessage("3D printer", why ? why : "No data", 1, nullptr);
    return;
  }

  bool paused = !strcmp(p.state, "pause");
  bool failed = !strcmp(p.state, "failed");
  bool done = !strcmp(p.state, "finish");
  bool preparing = !strcmp(p.state, "prepare") || !strcmp(p.state, "init") || !strcmp(p.state, "slicing");
  bool active = paused || preparing || !strcmp(p.state, "running");

  if (!active && !failed && !done) {
    // Idle, offline, or a state added since
    char state[20], line[24] = "";
    snprintf(state, sizeof(state), "%s", p.state);
    if (state[0] >= 'a' && state[0] <= 'z') state[0] -= 32;
    if (p.nozzle.valid && p.bed.valid)
      snprintf(line, sizeof(line), "Nozzle %.0f  Bed %.0f", p.nozzle.value, p.bed.value);
    drawMessage("3D printer", state, strlen(state) <= 10 ? 2 : 1, line[0] ? line : nullptr);
    return;
  }

  // --- Top line ---
  const char* problem = haStatusText(p.status);
  if (problem) {
    centredText(SCREEN_WIDTH / 2, 2, problem);
  } else {
    if (paused || failed) {
      drawAlert(failed ? "Print failed" : p.stage[0] ? p.stage : "Paused",
                millis() - p.stateSince < ALERT_FLASH_MS);
    } else {
      static Marquee name, stage;
      const char* doing = p.stage[0] ? p.stage : preparing ? "Preparing" : "";
      if (doing[0] && (!p.task[0] || (millis() / 6000) % 2 == 0)) drawMarquee(stage, 2, TOP_W, doing);
      else drawMarquee(name, 2, TOP_W, p.task[0] ? p.task : "Printing");
    }
    drawCornerClock();
  }

  // --- The number, with the percentage and the finishing time beside it ---
  if (done) {
    drawBigNumber(1, NUMBER_Y, "Done", 4);
  } else if (!failed && p.remaining.valid && p.remaining.value > 0) {
    drawTimeLeft(p.remaining.value);
    char s[16];
    if (p.progress.valid) {
      snprintf(s, sizeof(s), "%.0f%%", constrain(p.progress.value, 0.0f, 100.0f));
      rightText(SCREEN_WIDTH - 1, NUMBER_Y + 4, s);
    }
    time_t end = time(nullptr) + (time_t)(p.remaining.value * 60);
    struct tm t;
    localtime_r(&end, &t);
    // A paused print has no finishing time: it would move on with the clock
    if (!paused && t.tm_year > 120) {
      clockText(s, sizeof(s), t, false);
      rightText(SCREEN_WIDTH - 1, NUMBER_Y + 15, s);
    }
  } else {
    // Nothing known about the time yet, or any more
    char s[8] = "--";
    if (p.progress.valid) snprintf(s, sizeof(s), "%.0f", constrain(p.progress.value, 0.0f, 100.0f));
    int x = drawBigNumber(1, NUMBER_Y, s, 4);
    display.setTextSize(2);
    display.setCursor(x + 4, NUMBER_Y);
    display.print('%');
  }

  drawBar(0, BAR_Y, SCREEN_WIDTH, 7, p.progress.valid ? p.progress.value / 100.0f : 0);
}
