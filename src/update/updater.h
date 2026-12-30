/*
 * SmallOLED-PCMonitor - Updates from GitHub
 *
 * Looks for a newer version in the firmware branch of the repository a few
 * times a day and, when allowed to, installs it during the night. The download
 * is verified HTTPS, and a version that does not manage to run is undone by the
 * bootloader and not tried again.
 */

#ifndef UPDATER_H
#define UPDATER_H

#include <Arduino.h>

// Folder of the firmware branch; publish.py fills it
#define UPDATE_BASE_URL "https://raw.githubusercontent.com/quantumicrowave/SmallOLED-PCMonitor/firmware/"
// Local hour in which updates are installed
#define UPDATE_HOUR 4

enum UpdateState : uint8_t {
  UPDATE_IDLE = 0,    // not checked since boot
  UPDATE_CHECKING,
  UPDATE_CURRENT,     // nothing newer
  UPDATE_AVAILABLE,
  UPDATE_INSTALLING,
  UPDATE_FAILED,      // see updateError()
};

void updateLoop();

UpdateState updateState();
const char* updateLatest();      // newest version seen, "" before the first check
const char* updateError();
int updateProgress();            // percent while installing
unsigned long updateCheckedAt(); // millis() of the last finished check, 0 = none
// The newest version was installed before and did not hold
bool updateSkipped();

// Check now (call from loop())
void updateCheckNow();
// Install the version that is available, whatever the hour
void updateInstallNow();

// Tells the bootloader to keep this firmware. Happens by itself after a minute
// on the network; call it before any restart that is meant to happen.
void updateConfirm();

// Name of this device's file, without its version folder
const char* updateFileName();

#endif // UPDATER_H
