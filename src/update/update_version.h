/*
 * SmallOLED-PCMonitor - Comparing firmware versions
 *
 * No Arduino dependencies, so it also compiles on a PC.
 */

#pragma once

#include <stdio.h>
#include <string.h>

// Reads "2.1.0", "v2.1.0" and "2.1.0\n". Anything else is refused, because the
// result ends up in a download address.
inline bool parseVersion(const char* s, int out[3]) {
  if (*s == 'v') s++;
  int used = 0;
  if (sscanf(s, "%3d.%3d.%3d%n", &out[0], &out[1], &out[2], &used) != 3) return false;
  for (int i = 0; i < 3; i++) if (out[i] < 0) return false;
  for (s += used; *s; s++) if (*s != '\n' && *s != '\r' && *s != ' ') return false;
  return true;
}

inline bool newerVersion(const char* candidate, const char* current) {
  int a[3], b[3];
  if (!parseVersion(candidate, a) || !parseVersion(current, b)) return false;
  for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
  return false;
}
