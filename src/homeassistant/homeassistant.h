/*
 * SmallOLED-PCMonitor - Home Assistant Module
 *
 * Reads one temperature and one humidity entity through the Home Assistant
 * REST API, the same way the weather module works: a short-lived FreeRTOS task
 * fetches every 30 seconds into a small struct the render loop reads.
 */

#ifndef HOMEASSISTANT_H
#define HOMEASSISTANT_H

#include <Arduino.h>

#define HA_STYLE_ID 30

// Readings older than this are no longer shown
#define HA_STALE_MS (10UL * 60UL * 1000UL)

enum HaStatus : uint8_t {
  HA_WAITING = 0,     // nothing fetched since boot or since the settings changed
  HA_OK,
  HA_NO_CONNECTION,
  HA_BAD_TOKEN,
  HA_NO_ENTITY,       // Home Assistant does not know at least one of the entities
  HA_BAD_REPLY,
};

struct HaReading {
  bool valid;         // false when missing or not a number ("unavailable")
  float value;
};

struct HaData {
  HaStatus status;    // result of the last fetch
  bool hasData;       // fetchedAt and the readings below are set
  HaReading temp;
  HaReading humidity;
  char tempUnit;      // 'C' or 'F', as Home Assistant reports it
  unsigned long fetchedAt;
};

// Call from loop(). Starts a one-shot fetch task when a fetch is due; returns
// at once while Home Assistant is not set up or not on screen.
void haLoop();

// Thread-safe snapshot of the latest data
HaData getHaData();

// True once address, token and at least one entity are set
bool haConfigured();

// Drop the readings and fetch again (call from loop() after the settings change)
void haSettingsChanged();

#endif // HOMEASSISTANT_H
