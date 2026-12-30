/*
 * SmallOLED-PCMonitor - MQTT broker settings
 *
 * The settings struct and the checks the web form and an imported file go
 * through. No Arduino dependencies, so it also compiles on a PC. The password
 * follows the rules of the Home Assistant token, see ha_config.h: never sent
 * back out, and only ever used with the address it was entered for.
 */

#pragma once

#include "../homeassistant/ha_config.h"

#define MQTT_DEFAULT_PORT 1883

struct MqttConfig {
  char host[64];           // empty = not used
  uint16_t port;
  char user[65];           // empty = broker without a login
  char password[65];
};

// Accepts "host", "host:port" and "mqtt://host:port"
inline const char* mqttParseAddress(const char* in, char* host, size_t hostSize, uint16_t* port) {
  char buf[128];
  if (!haCopyTrimmed(buf, sizeof(buf), in)) return "MQTT address is too long";
  for (char* c = buf; *c; c++) *c = (char)tolower((unsigned char)*c);
  host[0] = '\0';
  *port = MQTT_DEFAULT_PORT;
  if (!buf[0]) return nullptr;
  char* p = !strncmp(buf, "mqtt://", 7) ? buf + 7 : buf;
  char* colon = strchr(p, ':');
  if (colon) {
    char* end;
    long n = strtol(colon + 1, &end, 10);
    if (!isdigit((unsigned char)colon[1]) || *end || n < 1 || n > 65535)
      return "MQTT address must look like 192.168.1.10 or 192.168.1.10:1883";
    *port = (uint16_t)n;
    *colon = '\0';
  }
  for (char* c = p; *c; c++)
    if (!isalnum((unsigned char)*c) && *c != '.' && *c != '-' && *c != '_')
      return "MQTT address must look like 192.168.1.10 or 192.168.1.10:1883";
  if (!*p || strlen(p) >= hostSize) return "MQTT address must look like 192.168.1.10 or 192.168.1.10:1883";
  strcpy(host, p);
  return nullptr;
}

// Checks new settings and stores them in `cfg`. An empty password keeps the
// saved one, unless the address changed. An empty address removes everything.
// Returns an error for the user and leaves `cfg` alone when something is wrong.
inline const char* mqttUpdateConfig(MqttConfig& cfg, const char* address, const char* user,
                                    const char* password) {
  MqttConfig next = {};
  const char* err = mqttParseAddress(address ? address : "", next.host, sizeof(next.host), &next.port);
  if (err) return err;
  if (next.host[0]) {
    if (!haCopyTrimmed(next.user, sizeof(next.user), user ? user : "")) return "MQTT user is too long";
    // The name ends up in the settings page and in the exported file
    for (const char* c = next.user; *c; c++)
      if ((unsigned char)*c < ' ' || strchr("\"\\<>&%", *c)) return "MQTT user contains a character that is not allowed";
    if (!password) password = "";
    if (strlen(password) >= sizeof(next.password)) return "MQTT password is too long";
    if (next.user[0]) strcpy(next.password, password);
    if (next.user[0] && !next.password[0] && cfg.password[0]) {
      if (strcmp(next.host, cfg.host) || next.port != cfg.port)
        return "The MQTT address changed: enter the password again";
      strcpy(next.password, cfg.password);
    }
  }
  cfg = next;
  return nullptr;
}
