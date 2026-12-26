/*
 * SmallOLED-PCMonitor - Screen selection and sleep
 */

#include "screens.h"

#include <time.h>

#include "../clocks/clock_globals.h"
#include "../clocks/clocks.h"
#include "../config/config.h"
#include "../display/display.h"
#include "../homeassistant/ha_parse.h"
#include "../homeassistant/homeassistant.h"

// With a print and music at once the two screens take turns
#define SCREEN_SHARE_MS 15000UL
// Players drop out of "playing" for a moment between tracks
#define MEDIA_LINGER_MS 8000UL
// Player state this old says nothing about now
#define MEDIA_STALE_MS 60000UL
// How long a finished or failed print stays up
#define PRINT_DONE_MS (5UL * 60UL * 1000UL)

// Stands for "the clock the user picked" among the style ids
#define SCREEN_CLOCK 255

static int manualScreen = -1;  // -1: automatic
static unsigned long manualSince = 0;

static bool playing = false;
static unsigned long lastPlaying = 0;
static bool printing = false;
static bool printDone = false;
static unsigned long printDoneAt = 0;

static bool idleRoom = false;  // with nothing else to show: room instead of clock
static unsigned long idleSince = 0;

static bool windowOpen = false;
static unsigned long windowOpenedAt = 0;
static bool asleep = false;

static bool isOneOf(const char* s, const char* const* list) {
  for (; *list; list++) if (!strcmp(s, *list)) return true;
  return false;
}

static void watchPrinter() {
  static const char* const ACTIVE[] = {"running", "prepare", "pause", "init", "slicing", nullptr};
  static const char* const DONE[] = {"finish", "failed", nullptr};
  HaPrinter p = getHaPrinter();
  if (!haPrinterConfigured() || !p.hasData || millis() - p.fetchedAt > HA_STALE_MS) {
    printing = printDone = false;
    return;
  }
  bool now = isOneOf(p.state, ACTIVE);
  if (printing && !now && isOneOf(p.state, DONE)) {
    printDone = true;
    printDoneAt = millis();
  }
  if (now || millis() - printDoneAt > PRINT_DONE_MS) printDone = false;
  printing = now;
}

static void watchMedia() {
  HaMedia m = getHaMedia();
  bool now = haMediaConfigured() && m.hasData && millis() - m.fetchedAt < MEDIA_STALE_MS &&
             (!strcmp(m.state, "playing") || !strcmp(m.state, "buffering"));
  if (now) lastPlaying = millis();
  playing = now || (playing && millis() - lastPlaying < MEDIA_LINGER_MS);
}

bool printerBusy() { return printing || printDone; }
bool mediaPlaying() { return playing; }

// ---------- Night mode: off while the lights are off ----------

static void watchIdle() {
  if (settings.idleScreen != 2) {
    idleRoom = settings.idleScreen == 1;
    return;
  }
  if (millis() - idleSince < settings.idleSeconds * 1000UL) return;
  // Let a clock finish its minute change, but not forever
  if (!idleRoom && time_overridden && millis() - time_override_start < 45000) return;
  idleRoom = !idleRoom;
  idleSince = millis();
}

bool sleepWindowOpen() { return windowOpen; }
bool sleepActive() { return asleep; }

static void watchSleep() {
  struct tm t;
  bool open = settings.nightEnabled && peekLocalTime(&t) &&
              haInWindow(t.tm_hour * 60 + t.tm_min, settings.nightStart, settings.nightEnd);
  if (open && !windowOpen) windowOpenedAt = millis();
  windowOpen = open;

  bool sleep = false;  // without lights, night mode only dims
  if (open && haLightsReady(settings.ha)) {
    // Only an answer from this night counts, not the last one of the previous.
    // When Home Assistant stops answering, the lights stay as last seen.
    HaLights l = getHaLights();
    sleep = l.hasData && (long)(l.fetchedAt - windowOpenedAt) >= 0 && !l.anyOn;
  }
  if (sleep == asleep) return;
  asleep = sleep;
  Serial.println(asleep ? "Sleep: display off" : "Sleep: display back on");
  // At once, instead of waiting for the periodic brightness check
  refreshDisplayBrightnessNow();
}

// ---------- Screen choice ----------

static bool screenAvailable(uint8_t screen) {
  switch (screen) {
    case SCREEN_CLOCK: return true;
    case HA_STYLE_ID: return haRoomConfigured();
    case PRINTER_STYLE_ID: return haPrinterConfigured();
    case MEDIA_STYLE_ID: return haMediaConfigured();
  }
  return false;
}

static uint8_t currentScreen() {
  if (manualScreen >= 0 && screenAvailable(manualScreen)) return manualScreen;
  bool p = settings.printerAuto && printerBusy();
  bool m = settings.mediaAuto && mediaPlaying();
  if (p && m) m = (millis() / SCREEN_SHARE_MS) % 2;
  if (m) return MEDIA_STYLE_ID;
  if (p) return PRINTER_STYLE_ID;
  return idleRoom && haRoomConfigured() ? HA_STYLE_ID : SCREEN_CLOCK;
}

uint8_t activeScreenStyle() {
  uint8_t s = currentScreen();
  return s == SCREEN_CLOCK ? settings.clockStyle : s;
}

const char* activeScreenName() {
  switch (activeScreenStyle()) {
    case HA_STYLE_ID: return "room";
    case PRINTER_STYLE_ID: return "printer";
    case MEDIA_STYLE_ID: return "media";
    default: return "clock";
  }
}

static void holdScreen(uint8_t screen) {
  manualScreen = screen;
  manualSince = millis();
  nextDisplayUpdate = 0;  // draw the result now, not at the next frame slot
}

static void nextScreen() {
  static const uint8_t ORDER[] = {SCREEN_CLOCK, HA_STYLE_ID, PRINTER_STYLE_ID, MEDIA_STYLE_ID};
  const uint8_t count = sizeof(ORDER);
  uint8_t shown = currentScreen(), at = 0;
  while (at < count && ORDER[at] != shown) at++;
  for (uint8_t i = 1; i < count; i++) {
    uint8_t next = ORDER[(at + i) % count];
    if (screenAvailable(next)) {
      holdScreen(next);
      return;
    }
  }
  advanceClockStyle();  // only the clock is set up
}

void pressScreenButton() {
  nextDisplayUpdate = 0;
#if TOUCH_BUTTON_ENABLED
  if (handleTemporaryDisplayWake()) return;
#endif
  if (settings.buttonStyles) {
    advanceClockStyle();
    holdScreen(SCREEN_CLOCK);
  } else {
    nextScreen();
  }
}

bool selectScreen(const char* name) {
  static const struct { const char* name; uint8_t screen; } NAMES[] = {
      {"clock", SCREEN_CLOCK}, {"room", HA_STYLE_ID},
      {"printer", PRINTER_STYLE_ID}, {"media", MEDIA_STYLE_ID}};
  if (!strcmp(name, "auto")) {
    manualScreen = -1;
    nextDisplayUpdate = 0;
    return true;
  }
  for (const auto& n : NAMES) {
    if (strcmp(name, n.name) || !screenAvailable(n.screen)) continue;
    holdScreen(n.screen);
    return true;
  }
  return false;
}

void screensLoop() {
  watchPrinter();
  watchMedia();
  watchIdle();
  watchSleep();
  if (manualScreen >= 0 && millis() - manualSince >= settings.screenHold * 1000UL) manualScreen = -1;
}
