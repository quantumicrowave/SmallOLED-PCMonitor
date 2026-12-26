/*
 * SmallOLED-PCMonitor - Home Assistant connection settings
 *
 * The settings struct plus the checks every way in (web form, imported file)
 * goes through. No Arduino dependencies, so it also compiles on a PC.
 *
 * The token gives access to the user's Home Assistant, so two rules hold here:
 * it is never sent back out by the web server, and it only ever goes to the
 * address it was entered for - otherwise anyone who can reach the web page
 * could point the device at their own machine and collect it.
 */

#pragma once

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HA_DEFAULT_PORT 8123

struct HaConfig {
  char host[64];           // empty = not set up
  uint16_t port;
  char token[256];         // long-lived access token (about 183 characters)
  char tempEntity[80];     // empty = not shown
  char humEntity[80];
  char printerEntity[80];  // print status sensor of the Bambu Lab integration
  char mediaEntity[80];
  char lightEntities[200]; // comma separated, consulted during sleep hours
};

inline bool haServerReady(const HaConfig& c) { return c.host[0] && c.token[0]; }
inline bool haRoomReady(const HaConfig& c) {
  return haServerReady(c) && (c.tempEntity[0] || c.humEntity[0]);
}
inline bool haPrinterReady(const HaConfig& c) { return haServerReady(c) && c.printerEntity[0]; }
inline bool haMediaReady(const HaConfig& c) { return haServerReady(c) && c.mediaEntity[0]; }
inline bool haLightsReady(const HaConfig& c) { return haServerReady(c) && c.lightEntities[0]; }

// Copies `in` without surrounding whitespace; false when it does not fit
inline bool haCopyTrimmed(char* out, size_t size, const char* in) {
  while (isspace((unsigned char)*in)) in++;
  size_t len = strlen(in);
  while (len && isspace((unsigned char)in[len - 1])) len--;
  if (len >= size) return false;
  memcpy(out, in, len);
  out[len] = '\0';
  return true;
}

// Accepts "host", "host:port" and "http://host:port/". Everything ends up in an
// HTTP request, so only characters a host name can hold are let through.
inline const char* haParseAddress(const char* in, char* host, size_t hostSize, uint16_t* port) {
  char buf[128];
  if (!haCopyTrimmed(buf, sizeof(buf), in)) return "Home Assistant address is too long";
  for (char* c = buf; *c; c++) *c = (char)tolower((unsigned char)*c);
  host[0] = '\0';
  *port = HA_DEFAULT_PORT;
  if (!buf[0]) return nullptr;
  if (!strncmp(buf, "https://", 8))
    return "https is not supported: use the local http:// address of Home Assistant";
  char* p = !strncmp(buf, "http://", 7) ? buf + 7 : buf;
  size_t len = strlen(p);
  if (len && p[len - 1] == '/') p[len - 1] = '\0';
  char* colon = strchr(p, ':');
  if (colon) {
    char* end;
    long n = strtol(colon + 1, &end, 10);
    if (!isdigit((unsigned char)colon[1]) || *end || n < 1 || n > 65535)
      return "Home Assistant port must be 1-65535";
    *port = (uint16_t)n;
    *colon = '\0';
  }
  for (char* c = p; *c; c++)
    if (!isalnum((unsigned char)*c) && *c != '.' && *c != '-' && *c != '_')
      return "Home Assistant address must look like http://192.168.1.10:8123";
  if (!*p || strlen(p) >= hostSize)
    return "Home Assistant address must look like http://192.168.1.10:8123";
  strcpy(host, p);
  return nullptr;
}

inline bool haValidEntity(const char* s) {
  const char* dot = strchr(s, '.');
  if (!dot || dot == s || !dot[1]) return false;
  for (const char* c = s; *c; c++)
    if (c != dot && !(*c >= 'a' && *c <= 'z') && !isdigit((unsigned char)*c) && *c != '_') return false;
  return true;
}

inline bool haValidToken(const char* s) {
  for (; *s; s++)
    if (!isalnum((unsigned char)*s) && *s != '.' && *s != '-' && *s != '_') return false;
  return true;
}

// Splits off the next entry of a comma or space separated list. Returns the
// rest of the list, or nullptr when there was no entry left. An entry that does
// not fit comes back empty.
inline const char* haNextEntity(const char* list, char* out, size_t size) {
  while (*list == ',' || isspace((unsigned char)*list)) list++;
  if (!*list) return nullptr;
  size_t len = strcspn(list, ", \t\r\n");
  bool fits = len < size;
  if (fits) memcpy(out, list, len);
  out[fits ? len : 0] = '\0';
  return list + len;
}

// What a form or a file asks for. nullptr counts as empty.
struct HaForm {
  const char* address;
  const char* token;
  const char* temp;
  const char* hum;
  const char* printer;
  const char* media;
  const char* lights;
};

inline bool haTakeEntity(char* out, size_t size, const char* in, const char* domain) {
  if (!haCopyTrimmed(out, size, in ? in : "")) return false;
  if (!out[0]) return true;
  return haValidEntity(out) && (!domain || !strncmp(out, domain, strlen(domain)));
}

// Checks new settings and stores them in `cfg`. An empty token keeps the saved
// one, unless the address changed; an empty address removes everything the
// device knows about the server. Returns an error for the user and leaves `cfg`
// alone when something is wrong.
inline const char* haUpdateConfig(HaConfig& cfg, const HaForm& form) {
  HaConfig next = {};
  const char* err = haParseAddress(form.address ? form.address : "", next.host, sizeof(next.host),
                                   &next.port);
  if (err) return err;
  if (!haCopyTrimmed(next.token, sizeof(next.token), form.token ? form.token : "") ||
      !haValidToken(next.token))
    return "That is not a Home Assistant access token";
  if (!haTakeEntity(next.tempEntity, sizeof(next.tempEntity), form.temp, nullptr))
    return "Temperature entity must look like sensor.living_room_temperature";
  if (!haTakeEntity(next.humEntity, sizeof(next.humEntity), form.hum, nullptr))
    return "Humidity entity must look like sensor.living_room_humidity";
  if (!haTakeEntity(next.printerEntity, sizeof(next.printerEntity), form.printer, "sensor."))
    return "Printer entity must be the print status sensor, like sensor.a1_print_status";
  if (!haTakeEntity(next.mediaEntity, sizeof(next.mediaEntity), form.media, "media_player."))
    return "Media player must look like media_player.laptop";
  const char* list = form.lights ? form.lights : "";
  char one[80];
  size_t used = 0;
  while ((list = haNextEntity(list, one, sizeof(one)))) {
    if (!haValidEntity(one)) return "Lights must look like light.bedroom, light.desk";
    size_t need = strlen(one) + (used ? 1 : 0);
    if (used + need >= sizeof(next.lightEntities))
      return "Too many lights: use a light group from Home Assistant instead";
    used += snprintf(next.lightEntities + used, sizeof(next.lightEntities) - used, "%s%s",
                     used ? "," : "", one);
  }
  if (!next.host[0]) {
    next.token[0] = '\0';
  } else if (!next.token[0] && cfg.token[0]) {
    if (strcmp(next.host, cfg.host) || next.port != cfg.port)
      return "The Home Assistant address changed: enter the access token again";
    strcpy(next.token, cfg.token);
  }
  cfg = next;
  return nullptr;
}

// Entity states are strings; "unavailable", "unknown" and the like are not readings
inline bool haParseNumber(const char* s, float* out) {
  if (!s || !*s || isspace((unsigned char)*s)) return false;
  char* end;
  float v = strtof(s, &end);
  if (*end || !isfinite(v)) return false;
  *out = v;
  return true;
}
