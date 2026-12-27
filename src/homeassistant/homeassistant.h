/*
 * SmallOLED-PCMonitor - Home Assistant Module
 *
 * Reads four groups of entities through the Home Assistant REST API: room
 * sensors, a Bambu Lab printer, a media player and the lights that decide
 * whether the display may sleep. A short-lived FreeRTOS task fetches the groups
 * that are due into small structs the render loop reads.
 */

#ifndef HOMEASSISTANT_H
#define HOMEASSISTANT_H

#include <Arduino.h>

// Clock style ids of the Home Assistant screens
#define HA_STYLE_ID 30
#define PRINTER_STYLE_ID 31
#define MEDIA_STYLE_ID 32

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

// Every group starts with these three
//   status     result of the last fetch
//   hasData    fetchedAt and the values are set
//   fetchedAt  millis() of the last fetch that worked

struct HaData {
  HaStatus status;
  bool hasData;
  unsigned long fetchedAt;
  HaReading temp;
  HaReading humidity;
  char tempUnit;      // 'C' or 'F', as Home Assistant reports it
};

struct HaPrinter {
  HaStatus status;
  bool hasData;
  unsigned long fetchedAt;
  char state[16];     // running, pause, finish, failed, idle, offline, prepare, ...
  unsigned long stateSince;  // millis() when it was first seen in this state
  char stage[48];     // readable, "Changing filament"; empty while simply printing
  char task[64];
  HaReading progress;   // %
  HaReading remaining;  // minutes
  HaReading nozzle;
  HaReading bed;
};

struct HaMedia {
  HaStatus status;
  bool hasData;
  unsigned long fetchedAt;
  char state[16];     // playing, paused, idle, off, unavailable, ...
  char title[96];
  char artist[64];
  float duration;     // seconds, 0 when unknown
  float position;     // seconds, at fetchedAt
};

struct HaLights {
  HaStatus status;
  bool hasData;
  unsigned long fetchedAt;
  bool anyOn;
};

// Call from loop(). Starts a one-shot fetch task when something is due.
void haLoop();

// Thread-safe snapshots of the latest data
HaData getHaData();
HaPrinter getHaPrinter();
HaMedia getHaMedia();
HaLights getHaLights();

// True once address, token and the entity of that group are set
bool haRoomConfigured();
bool haPrinterConfigured();
bool haMediaConfigured();

// Drop all data and fetch again (call from loop() after the settings change)
void haSettingsChanged();

// Short text for the display, nullptr when all is well
const char* haStatusText(HaStatus s);

#endif // HOMEASSISTANT_H
