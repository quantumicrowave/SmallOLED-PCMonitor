/*
 * SmallOLED-PCMonitor - 3D printer screen (style 31)
 *
 * Job name, percentage, time left, finishing time and layers of a Bambu Lab
 * printer. The bar at the bottom shows the progress; with the Mario theme the
 * character walks on it, stopped by an enemy while the print is paused, and
 * collects a coin for every layer.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"
#include "walker.h"

#define PBAR_Y 57
#define PBAR_H 7

static void durationText(char* out, size_t size, float minutes) {
  int m = (int)ceilf(minutes);
  if (m >= 60) snprintf(out, size, "%dh%02dm", m / 60, m % 60);
  else snprintf(out, size, "%d min", m);
}

static void drawTemperatures(const HaPrinter& p, int y) {
  char line[24];
  if (!p.nozzle.valid || !p.bed.valid) return;
  snprintf(line, sizeof(line), "Nozzle %.0f  Bed %.0f", p.nozzle.value, p.bed.value);
  centredText(SCREEN_WIDTH / 2, y, line);
}

// Pausing and failing are what one wants to notice from across the room
static void drawAlert(const char* s) {
  static Marquee m;
  drawMarquee(m, 1, 92, s);
  if ((millis() / 600) % 2) return;
  for (int y = 0; y < 10; y++)
    for (int x = 0; x < 94; x++)
      display.drawPixel(x, y, display.getPixel(x, y) ? DISPLAY_BLACK : DISPLAY_WHITE);
}

static void drawPrinterWalker(const HaPrinter& p, bool paused, bool done, bool failed) {
  static Walker w;
  static float lastLayer = -1;
  static uint8_t enemyFrame = 0;

  float progress = p.progress.valid ? p.progress.value / 100.0f : 0;
  float target = 6 + constrain(progress, 0.0f, 1.0f) * (SCREEN_WIDTH - 12);
  bool working = !paused && !done && !failed;
  // Nothing printed yet: pace up and down while the printer heats and levels
  if (working && progress < 0.01f) target = (millis() / 4000) % 2 ? 60 : 10;
  walkerUpdate(w, target, working);

  if (p.layer.valid && p.layer.value != lastLayer) {
    if (lastLayer >= 0 && p.layer.value > lastLayer) {
      walkerHop(w);
      int coinX = (int)w.x + 7;
      walkerCoin(w, coinX > SCREEN_WIDTH - 5 ? (int)w.x - 11 : coinX, PBAR_Y - 9);
    }
    lastLayer = p.layer.value;
  }
  if (done && !w.airborne && (millis() / 1500) % 2 == 0) walkerHop(w, 2.4f);
  walkerDraw(w, PBAR_Y);

  if ((paused || failed) && walkerAt(w, target)) {
    int x = (int)w.x + 15;
    if (x > SCREEN_WIDTH - 6) x = (int)w.x - 15;
    enemyFrame = millis() / 60;
    drawGoomba(x, PBAR_Y, enemyFrame, false);
  }
}

void displayPrinterScreen() {
  display.setTextColor(DISPLAY_WHITE);
  HaPrinter p = getHaPrinter();
  bool fresh = p.hasData && millis() - p.fetchedAt < HA_STALE_MS;

  if (!haPrinterConfigured() || !fresh || p.status == HA_NO_ENTITY) {
    drawCornerClock();
    centredText(SCREEN_WIDTH / 2, 24, "3D printer");
    const char* why = haPrinterConfigured() ? haStatusText(p.status) : "Set it in the web UI";
    centredText(SCREEN_WIDTH / 2, 38, why ? why : "No data");
    if (!wifiConnected) drawNoWiFiIcon(0, 0);
    return;
  }

  bool paused = !strcmp(p.state, "pause");
  bool failed = !strcmp(p.state, "failed");
  bool done = !strcmp(p.state, "finish");
  bool preparing = !strcmp(p.state, "prepare") || !strcmp(p.state, "init") || !strcmp(p.state, "slicing");
  bool active = paused || preparing || !strcmp(p.state, "running");

  if (!active && !failed && !done) {
    // Idle, offline, or a state added since
    drawCornerClock();
    char state[20];
    snprintf(state, sizeof(state), "%s", p.state);
    if (state[0] >= 'a' && state[0] <= 'z') state[0] -= 32;
    centredText(SCREEN_WIDTH / 2, 14, "3D printer");
    centredText(SCREEN_WIDTH / 2, 27, state, strlen(state) <= 10 ? 2 : 1);
    drawTemperatures(p, 52);
    if (!wifiConnected) drawNoWiFiIcon(0, 0);
    return;
  }

  // --- Top line: the job, taking turns with what the printer is busy with ---
  if (paused || failed) {
    drawAlert(failed ? "Print failed" : p.stage[0] ? p.stage : "Paused");
  } else {
    static Marquee name, stage;
    const char* doing = done ? "Print finished" : p.stage[0] ? p.stage : preparing ? "Preparing" : "";
    bool showStage = doing[0] && (!p.task[0] || (millis() / 6000) % 2 == 0);
    if (showStage) drawMarquee(stage, 0, 92, doing);
    else drawMarquee(name, 0, 92, p.task[0] ? p.task : "Printing");
  }
  drawCornerClock();

  // --- Percentage, and the numbers beside it ---
  char s[16];
  if (p.progress.valid) snprintf(s, sizeof(s), "%.0f", constrain(p.progress.value, 0.0f, 100.0f));
  else strcpy(s, "--");
  display.setTextSize(3);
  display.setCursor(0, 14);
  display.print(s);
  display.setTextSize(1);
  display.setCursor((int)strlen(s) * 18, 14);
  display.print('%');

  int y = 13;
  if (done) {
    rightText(SCREEN_WIDTH, y, "Done!");
    y += 10;
  } else if (!failed && p.remaining.valid && p.remaining.value > 0) {
    durationText(s, sizeof(s), p.remaining.value);
    rightText(SCREEN_WIDTH, y, s);
    y += 10;
    time_t end = time(nullptr) + (time_t)(p.remaining.value * 60);
    struct tm t;
    localtime_r(&end, &t);
    if (!paused && t.tm_year > 120) {
      char at[24], hhmm[16];
      clockText(hhmm, sizeof(hhmm), t, false);
      snprintf(at, sizeof(at), "\x1a%s", hhmm);
      rightText(SCREEN_WIDTH, y, at);
      y += 10;
    }
  }
  if (p.layer.valid && p.layers.valid && p.layers.value > 0) {
    char layers[24];
    snprintf(layers, sizeof(layers), "%.0f/%.0f", p.layer.value, p.layers.value);
    rightText(SCREEN_WIDTH, y, layers);
  }

  // --- Bottom ---
  drawBar(0, PBAR_Y, SCREEN_WIDTH, PBAR_H, p.progress.valid ? p.progress.value / 100.0f : 0);
  const char* problem = haStatusText(p.status);
  if (problem) centredText(SCREEN_WIDTH / 2, 45, problem);
  else if (settings.marioScreens) drawPrinterWalker(p, paused, done, failed);
  else drawTemperatures(p, 45);
}
