/*
 * SmallOLED-PCMonitor - Now playing screen (style 32)
 *
 * Title in double size, artist and position of a Home Assistant media player.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"

static void trackTime(char* out, size_t size, float seconds) {
  int s = (int)seconds;
  if (s >= 3600) snprintf(out, size, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
  else snprintf(out, size, "%d:%02d", s / 60, s % 60);
}

static void drawPlayState(bool playing) {
  if (playing) {
    display.fillTriangle(1, 1, 1, 9, 7, 5, DISPLAY_WHITE);
  } else {
    display.fillRect(1, 1, 3, 9, DISPLAY_WHITE);
    display.fillRect(6, 1, 3, 9, DISPLAY_WHITE);
  }
  display.setTextSize(1);
  display.setCursor(12, 2);
  display.print(playing ? "Playing" : "Paused");
}

void displayMediaScreen() {
  display.setTextColor(DISPLAY_WHITE);
  HaMedia m = getHaMedia();
  bool fresh = m.hasData && millis() - m.fetchedAt < HA_STALE_MS;
  bool playing = !strcmp(m.state, "playing") || !strcmp(m.state, "buffering");
  bool something = playing || !strcmp(m.state, "paused");
  const char* problem = haMediaConfigured() ? haStatusText(m.status) : "Set it in the web UI";

  if (!haMediaConfigured() || !fresh || m.status == HA_NO_ENTITY || !something) {
    display.setTextSize(1);
    display.setCursor(1, 2);
    display.print("Now playing");
    drawCornerClock();
    centredText(SCREEN_WIDTH / 2, 32, problem ? problem : fresh ? "Nothing" : "No data");
    return;
  }

  if (problem) {
    centredText(SCREEN_WIDTH / 2, 2, problem);
  } else {
    drawPlayState(playing);
    drawCornerClock();
  }

  static Marquee title, artist;
  drawMarquee(title, 20, SCREEN_WIDTH, m.title[0] ? m.title : "Unknown title", 2);
  drawMarquee(artist, 40, SCREEN_WIDTH, m.artist);

  if (!(m.duration > 0)) return;
  float position = m.position;
  if (playing) position += (millis() - m.fetchedAt) / 1000.0f;
  if (position > m.duration) position = m.duration;
  // The bar sits between the two times. Its place follows from the longer one,
  // the length of the track, so that it stays put while the position counts up.
  char s[16];
  trackTime(s, sizeof(s), m.duration);
  rightText(SCREEN_WIDTH - 1, 56, s);
  int side = (int)strlen(s) * 6 + 5;
  drawBar(side, 57, SCREEN_WIDTH - 2 * side, 5, position / m.duration);
  trackTime(s, sizeof(s), position);
  display.setTextSize(1);
  display.setCursor(1, 56);
  display.print(s);
}
