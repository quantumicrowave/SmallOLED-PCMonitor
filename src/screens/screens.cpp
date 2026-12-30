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
#include "../mqtt/mqtt.h"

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

static int pinnedScreen = -1;  // chosen in Home Assistant, until it chooses again; -1: automatic
static int manualScreen = -1;  // chosen with the button, for a while; -1: none
static unsigned long manualSince = 0;

static bool playing = false;
static unsigned long lastPlaying = 0;
static bool printing = false;
static bool printDone = false;
static unsigned long printDoneAt = 0;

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

bool sleepWindowOpen() { return windowOpen; }
// Looked up instead of kept, so that it holds from the first moment after a start
bool sleepActive() { return mqttConfigured() ? !settings.displayOn : asleep; }

static void watchSleep() {
  if (mqttConfigured()) {
    windowOpen = asleep = false;
    return;
  }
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

// ---------- On and off ----------

bool displaySwitchedOn() {
  return !isDisplayForcedOff() && settings.displayBrightness && (settings.displayOn || !mqttConfigured());
}

void switchDisplay(bool on) {
  if (!mqttConfigured()) {
    setDisplayForcedOff(!on);
    return;
  }
  settings.displayOn = on;
  mqttSaveSoon();
#if TOUCH_BUTTON_ENABLED
  endTemporaryDisplayWake();
#endif
  setDisplayForcedOff(false);  // applies what was just set
  nextDisplayUpdate = 0;
}

// ---------- Screen choice ----------

static bool screenAvailable(uint8_t screen) {
  switch (screen) {
    case SCREEN_CLOCK: return true;
    case PRINTER_STYLE_ID: return haPrinterConfigured();
    case MEDIA_STYLE_ID: return haMediaConfigured();
  }
  return false;
}

static uint8_t currentScreen() {
  if (manualScreen >= 0 && screenAvailable(manualScreen)) return manualScreen;
  if (pinnedScreen >= 0 && screenAvailable(pinnedScreen)) return pinnedScreen;
  bool p = settings.printerAuto && printerBusy();
  bool m = settings.mediaAuto && mediaPlaying();
  if (p && m) m = (millis() / SCREEN_SHARE_MS) % 2;
  if (m) return MEDIA_STYLE_ID;
  if (p) return PRINTER_STYLE_ID;
  return SCREEN_CLOCK;
}

uint8_t activeScreenStyle() {
  uint8_t s = currentScreen();
  return s == SCREEN_CLOCK ? settings.clockStyle : s;
}

const char* activeScreenName() {
  switch (activeScreenStyle()) {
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
  static const uint8_t ORDER[] = {SCREEN_CLOCK, PRINTER_STYLE_ID, MEDIA_STYLE_ID};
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

static const struct { const char* name; uint8_t screen; } NAMES[] = {
    {"clock", SCREEN_CLOCK}, {"printer", PRINTER_STYLE_ID}, {"media", MEDIA_STYLE_ID}};

bool selectScreen(const char* name) {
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

void pinScreen(const char* name) {
  pinnedScreen = manualScreen = -1;
  for (const auto& n : NAMES)
    if (!strcmp(name, n.name)) pinnedScreen = n.screen;
  nextDisplayUpdate = 0;
}

const char* pinnedScreenName() {
  for (const auto& n : NAMES)
    if (pinnedScreen == n.screen) return n.name;
  return "auto";
}

void screensLoop() {
  watchPrinter();
  watchMedia();
  watchSleep();
  if (manualScreen >= 0 && millis() - manualSince >= settings.screenHold * 1000UL) manualScreen = -1;
}
