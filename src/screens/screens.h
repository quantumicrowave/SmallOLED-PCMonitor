/*
 * SmallOLED-PCMonitor - Screen selection and sleep
 *
 * Decides what the panel shows: the clock the user picked, or the printer or
 * player screen - because something is printing or playing, or because a
 * button asked for it. Also turns the panel off in night mode once the lights
 * are off.
 */

#ifndef SCREENS_H
#define SCREENS_H

#include <Arduino.h>

// Call from loop() after haLoop()
void screensLoop();

// Style id of the screen to draw now (a clock style, or 31-32)
uint8_t activeScreenStyle();

// "clock", "printer" or "media"
const char* activeScreenName();

// One press of the button, wherever it comes from: wakes a dark panel,
// otherwise moves to the next screen (or clock style, as configured).
void pressScreenButton();

// Shows a screen by name for the configured hold time; "auto" gives the choice
// back at once. False when there is no such screen or it is not set up.
bool selectScreen(const char* name);

// The same for as long as Home Assistant wants, "auto" for no choice. The button
// still goes before it for the hold time.
void pinScreen(const char* name);
const char* pinnedScreenName();

// The panel as a light. Without MQTT, off is only until the next start.
void switchDisplay(bool on);
bool displaySwitchedOn();

// True while a print runs (or has just ended), or something plays
bool printerBusy();
bool mediaPlaying();

// Night mode is on now / the panel should be off, because the lights are or
// because Home Assistant switched it off
bool sleepWindowOpen();
bool sleepActive();

#endif // SCREENS_H
