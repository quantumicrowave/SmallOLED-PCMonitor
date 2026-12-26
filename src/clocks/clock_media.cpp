/*
 * SmallOLED-PCMonitor - Now playing screen (style 32)
 *
 * Title, artist and position of a Home Assistant media player. With the Mario
 * theme the character walks along the progress bar and takes a coin for every
 * new track.
 */

#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "clock_globals.h"
#include "clocks.h"
#include "screen_draw.h"
#include "walker.h"

static void trackTime(char* out, size_t size, float seconds) {
  int s = (int)seconds;
  if (s >= 3600) snprintf(out, size, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
  else snprintf(out, size, "%d:%02d", s / 60, s % 60);
}

static void drawPlayState(bool playing) {
  if (playing) {
    display.fillTriangle(0, 0, 0, 6, 5, 3, DISPLAY_WHITE);
  } else {
    display.fillRect(0, 0, 2, 7, DISPLAY_WHITE);
    display.fillRect(4, 0, 2, 7, DISPLAY_WHITE);
  }
}

static void drawMediaWalker(const HaMedia& m, bool playing, float fraction, int ground) {
  static Walker w;
  static char lastTitle[sizeof(m.title)] = "";
  static unsigned long lastHop = 0;

  float target;
  if (m.duration > 0) target = 6 + fraction * (SCREEN_WIDTH - 12);
  else target = playing ? ((millis() / 6000) % 2 ? SCREEN_WIDTH - 10 : 10) : w.x;
  walkerUpdate(w, target, playing);

  if (strcmp(lastTitle, m.title)) {
    if (lastTitle[0]) {
      walkerHop(w, 2.4f);
      walkerCoin(w, w.x > SCREEN_WIDTH - 14 ? (int)w.x - 11 : (int)w.x + 7, ground - 8);
    }
    snprintf(lastTitle, sizeof(lastTitle), "%s", m.title);
  } else if (playing && millis() - lastHop > 2000) {
    lastHop = millis();
    walkerHop(w, 2.0f);
  }
  walkerDraw(w, ground);
}

void displayMediaScreen() {
  display.setTextColor(DISPLAY_WHITE);
  HaMedia m = getHaMedia();
  bool fresh = m.hasData && millis() - m.fetchedAt < HA_STALE_MS;
  bool playing = !strcmp(m.state, "playing") || !strcmp(m.state, "buffering");
  bool something = playing || !strcmp(m.state, "paused");

  drawCornerClock();
  if (!haMediaConfigured() || !fresh || m.status == HA_NO_ENTITY || !something) {
    centredText(SCREEN_WIDTH / 2, 24, "Now playing");
    const char* why = haMediaConfigured() ? haStatusText(m.status) : "Set it in the web UI";
    centredText(SCREEN_WIDTH / 2, 38, why ? why : fresh ? "Nothing" : "No data");
    if (!wifiConnected) drawNoWiFiIcon(0, 0);
    return;
  }

  drawPlayState(playing);
  const char* problem = haStatusText(m.status);
  if (problem) centredText(50, 0, problem);

  bool mario = settings.marioScreens;
  static Marquee title, artist;
  drawMarquee(title, mario ? 11 : 13, SCREEN_WIDTH, m.title[0] ? m.title : "Unknown title", 2);
  drawMarquee(artist, mario ? 29 : 33, SCREEN_WIDTH, m.artist);

  float position = m.position;
  if (playing) position += (millis() - m.fetchedAt) / 1000.0f;
  if (m.duration > 0 && position > m.duration) position = m.duration;
  float fraction = m.duration > 0 ? position / m.duration : 0;

  const int bar = mario ? 50 : 47;
  if (m.duration > 0) {
    drawBar(0, bar, SCREEN_WIDTH, 4, fraction);
    char s[16];
    trackTime(s, sizeof(s), position);
    display.setTextSize(1);
    display.setCursor(0, 56);
    display.print(s);
    trackTime(s, sizeof(s), m.duration);
    rightText(SCREEN_WIDTH, 56, s);
  } else if (mario) {
    display.drawFastHLine(0, bar, SCREEN_WIDTH, DISPLAY_WHITE);
  }
  if (mario) drawMediaWalker(m, playing, fraction, bar);
}
