#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every renderer the rotation can show, in the order it used before the
// rotation became configurable. Style 4 is an alias of 3 and 9 is the rotation
// itself, so neither appears here.
static const uint8_t CYCLE_STYLES[] = {1, 0, 3, 2, 5, 6, 7, 8, 10, 11, 16, 18, 19, 14, 30};
static const unsigned CYCLE_COUNT = sizeof(CYCLE_STYLES);
static const char CYCLE_DEFAULT[] =
    "1:300,0:300,3:300,2:300,5:300,6:300,7:300,8:300,10:300,11:300,16:300,18:300,19:300,14:300,30:300";

// A config written by a firmware that shipped fewer styles is still accepted:
// its entries keep their order and durations and the styles added since are
// appended disabled. Only sets at least this long can be read that way, so a
// truncated or corrupt string is still rejected.
static const unsigned CYCLE_MIN_LEGACY = 8;

struct CycleEntry { uint8_t style; uint16_t seconds; };

// Parses "style:seconds,..." into `entries`. Zero seconds disables an entry;
// anything else must be 5-3600. Every style must appear exactly once. Returns
// false unless at least one entry is left enabled, so a rotation can never end
// up with nothing to draw.
inline bool parseCycleConfig(const char* p, CycleEntry* entries) {
  if (!p) return false;
  uint32_t seen = 0;
  bool hasFallback = false;
  for (unsigned i = 0; i < CYCLE_COUNT; ++i) {
    if (*p < '0' || *p > '9') return false;
    char* end;
    long id = strtol(p, &end, 10);
    if (*end != ':') return false;
    p = end + 1;
    if (*p < '0' || *p > '9') return false;
    long seconds = strtol(p, &end, 10);
    if (seconds != 0 && (seconds < 5 || seconds > 3600)) return false;
    int index = -1;
    for (unsigned j = 0; j < CYCLE_COUNT; ++j)
      if (id == CYCLE_STYLES[j]) index = (int)j;
    if (index < 0 || (seen & (1UL << index))) return false;
    seen |= 1UL << index;
    entries[i] = {(uint8_t)id, (uint16_t)seconds};
    if (seconds) hasFallback = true;
    unsigned count = i + 1;
    if (!*end && count >= CYCLE_MIN_LEGACY && count < CYCLE_COUNT &&
        seen == ((1UL << count) - 1)) {
      for (unsigned j = count; j < CYCLE_COUNT; ++j) entries[j] = {CYCLE_STYLES[j], 0};
      return hasFallback;
    }
    if (i + 1 == CYCLE_COUNT) { if (*end) return false; }
    else { if (*end != ',') return false; }
    p = end + 1;
  }
  return hasFallback;
}

// Versions 2.0.0 to 2.1.1 listed the printer and player screens (31, 32) here
// too. Removes them in place.
inline void dropHomeScreens(char* config) {
  char* out = config;
  for (const char* p = config; *p;) {
    size_t len = strcspn(p, ",");
    bool home = len > 3 && p[0] == '3' && (p[1] == '1' || p[1] == '2') && p[2] == ':';
    if (!home) {
      if (out != config) *out++ = ',';
      memmove(out, p, len);
      out += len;
    }
    p += len;
    if (*p) p++;
  }
  *out = '\0';
}

// The reverse of parseCycleConfig(). `out` needs the size of settings.cycleConfig.
inline void writeCycleConfig(const CycleEntry* entries, char* out, size_t size) {
  size_t at = 0;
  for (unsigned i = 0; i < CYCLE_COUNT && at < size; ++i)
    at += snprintf(out + at, size - at, "%s%u:%u", i ? "," : "", entries[i].style, entries[i].seconds);
}
