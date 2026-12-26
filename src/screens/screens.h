/*
 * SmallOLED-PCMonitor - Screen selection and sleep
 *
 * Decides what the panel shows: the clock the user picked, or one of the Home
 * Assistant screens - because something is printing or playing, or because a
 * button asked for it. Also turns the panel off during sleep hours while the
 * lights are off.
 */

#ifndef SCREENS_H
#define SCREENS_H

#include <Arduino.h>

// Call from loop() after haLoop()
void screensLoop();

// Style id of the screen to draw now (a clock style, or 30-32)
uint8_t activeScreenStyle();

// "clock", "room", "printer" or "media"
const char* activeScreenName();

// One press of the button, wherever it comes from: wakes a dark panel,
// otherwise moves to the next screen (or clock style, as configured).
void pressScreenButton();

// Shows a screen by name for the configured hold time; "auto" gives the choice
// back at once. False when there is no such screen or it is not set up.
bool selectScreen(const char* name);

// True while a print runs (or has just ended), or something plays
bool printerBusy();
bool mediaPlaying();

// The clock is inside the sleep hours / the panel should be off because of them
bool sleepWindowOpen();
bool sleepActive();

#endif // SCREENS_H
