/*
 * SmallOLED-PCMonitor - Settings Module Header
 *
 * Declarations for settings persistence functions.
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include "../config/config.h"
#include <Preferences.h>

// Initialize settings (load from NVS or set defaults)
void loadSettings();

// Save current settings to NVS
void saveSettings();

// Persist single items without the ~220 ms full rewrite
void saveClockStyle();
void saveDisplayState();  // on or off, and brightness
// Up to 2.3.3 the room readings were a screen beside the clock: 1 instead of it,
// 2 in turn with it. Turns that into the clock style or rotation that does the same.
void setStyleFromIdleScreen(int idleScreen, int seconds);
// Up to 2.0.0 dimming and lights-off sleep were two schedules. Folds them into
// night mode so that the display keeps doing what it did.
void setNightFromLegacy(bool dimOn, uint8_t dimStart, uint8_t dimEnd, bool sleepOn,
                        uint16_t sleepStart, uint16_t sleepEnd);
void saveLedState();

// Brightness helpers
uint8_t sanitizeBrightnessValue(uint8_t value);
bool isZeroBrightnessAllowed();
void sanitizeBrightnessSettings();

extern Preferences preferences;

#endif // SETTINGS_H
