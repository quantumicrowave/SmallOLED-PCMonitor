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
// Up to 2.1.1 the Home Assistant screens were clock styles. Turns such a choice
// into the matching idleScreen.
void setIdleFromLegacy(bool roomInRotation);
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
