/*
 * SmallOLED-PCMonitor - Home Assistant Module
 *
 * One GET /api/states/<entity> per entity. Plain HTTP on a bare WiFiClient for
 * the reasons given in weather.cpp; Home Assistant serves it on the local
 * network by default. The template endpoint could return everything at once, but
 * it is reserved for administrators and the README advises a user that is not.
 */

#include "homeassistant.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <lwip/netdb.h>
#include <time.h>

#include "../config/config.h"
#include "../display/display.h"
#include "../screens/screens.h"
#include "ha_parse.h"

enum HaGroup : uint8_t { GROUP_ROOM = 0, GROUP_PRINTER, GROUP_MEDIA, GROUP_LIGHTS, GROUPS };

static const unsigned long GROUP_INTERVAL_MS[GROUPS] = {30000, 10000, 4000, 5000};
#define HA_RETRY_MS 15000UL
// Every rejected login raises a notification in Home Assistant and counts
// towards its IP ban, so a refused token is not retried at the normal pace.
#define HA_BAD_TOKEN_INTERVAL_MS (60UL * 60UL * 1000UL)
#define HA_CONNECT_TIMEOUT_MS 5000
#define HA_TASK_STACK 8192

static HaData room = {};
static HaPrinter printer = {};
static HaMedia media = {};
static HaLights lights = {};
static portMUX_TYPE haMux = portMUX_INITIALIZER_UNLOCKED;

// The task works on its own copy of the settings. loop() writes it only while
// no task runs. `generation` moves on every settings change, so a result that
// belongs to the previous settings is recognised and dropped.
static HaConfig request;
static uint8_t requestGroups = 0;
static uint32_t requestGeneration = 0;
static uint32_t generation = 0;

// Set by loop() before the task starts, cleared by the task as its last act.
// nextDue belongs to whichever side fetchBusy says.
static volatile bool fetchBusy = false;
static bool fetchKick = true;
static unsigned long nextDue[GROUPS] = {};

bool haRoomConfigured() { return haRoomReady(settings.ha); }
bool haPrinterConfigured() { return haPrinterReady(settings.ha); }
bool haMediaConfigured() { return haMediaReady(settings.ha); }

template <typename T>
static T snapshot(const T& shared) {
  portENTER_CRITICAL(&haMux);
  T copy = shared;
  portEXIT_CRITICAL(&haMux);
  return copy;
}

HaData getHaData() { return snapshot(room); }
HaPrinter getHaPrinter() { return snapshot(printer); }
HaMedia getHaMedia() { return snapshot(media); }
HaLights getHaLights() { return snapshot(lights); }

const char* haStatusText(HaStatus s) {
  switch (s) {
    case HA_WAITING:       return "Connecting to HA...";
    case HA_NO_CONNECTION: return "Can't reach HA";
    case HA_BAD_TOKEN:     return "HA token rejected";
    case HA_NO_ENTITY:     return "HA entity not found";
    case HA_BAD_REPLY:     return "Bad reply from HA";
    default:               return nullptr;
  }
}

// getaddrinfo instead of WiFi.hostByName(): this can run at the same time as
// the weather fetch, and hostByName keeps its result in shared state.
static bool resolveHost(const char* host, IPAddress& ip) {
  struct addrinfo hints = {};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  struct addrinfo* found = nullptr;
  if (getaddrinfo(host, nullptr, &hints, &found) != 0 || !found) return false;
  ip = IPAddress(((struct sockaddr_in*)found->ai_addr)->sin_addr.s_addr);
  freeaddrinfo(found);
  return true;
}

// Fetches one entity into `doc`: its state and the attributes named in `attrs`,
// a list that ends with nullptr.
static HaStatus fetchEntity(IPAddress ip, const char* entity, const char* const* attrs,
                            JsonDocument& doc) {
  WiFiClient client;
  if (!client.connect(ip, request.port, HA_CONNECT_TIMEOUT_MS)) return HA_NO_CONNECTION;
  client.setTimeout(10);  // seconds

  // HTTP/1.0 with Connection: close, so the body is neither chunked nor kept alive
  String req;
  req.reserve(512);
  req += "GET /api/states/";
  req += entity;
  req += " HTTP/1.0\r\nHost: ";
  req += request.host;
  req += ":";
  req += request.port;
  req += "\r\nAuthorization: Bearer ";
  req += request.token;
  req += "\r\nAccept: application/json\r\nConnection: close\r\n\r\n";
  client.print(req);

  String statusLine = client.readStringUntil('\n');
  if (!statusLine.length()) return HA_NO_CONNECTION;
  int code = statusLine.startsWith("HTTP/1.") ? statusLine.substring(9, 12).toInt() : 0;
  if (code == 401 || code == 403) return HA_BAD_TOKEN;  // 403: this address is banned
  if (code == 404) return HA_NO_ENTITY;
  if (code != 200 || !client.find("\r\n\r\n")) return HA_BAD_REPLY;

  JsonDocument filter;
  filter["state"] = true;
  for (; *attrs; attrs++) filter["attributes"][*attrs] = true;
  if (deserializeJson(doc, client, DeserializationOption::Filter(filter))) return HA_BAD_REPLY;
  return doc["state"].is<const char*>() ? HA_OK : HA_BAD_REPLY;
}

static const char* const NO_ATTRS[] = {nullptr};
static const char* const UNIT_ATTR[] = {"unit_of_measurement", nullptr};

// `unit` receives the unit when there is one
static HaStatus fetchNumber(IPAddress ip, const char* entity, HaReading& reading, char* unit,
                            size_t unitSize) {
  JsonDocument doc;
  HaStatus s = fetchEntity(ip, entity, UNIT_ATTR, doc);
  if (s != HA_OK) return s;
  reading.valid = haParseNumber(doc["state"], &reading.value);
  if (unit) snprintf(unit, unitSize, "%s", doc["attributes"]["unit_of_measurement"] | "");
  return HA_OK;
}

// A missing entity does not stop the rest of its group from being shown;
// anything else that goes wrong would only go wrong again.
static bool goOn(HaStatus s, HaStatus& result) {
  if (s != HA_OK) result = s;
  return s == HA_OK || s == HA_NO_ENTITY;
}

static HaStatus fetchRoom(IPAddress ip, HaData& out) {
  HaStatus result = HA_OK;
  char unit[8] = "";
  if (request.tempEntity[0] &&
      !goOn(fetchNumber(ip, request.tempEntity, out.temp, unit, sizeof(unit)), result))
    return result;
  out.tempUnit = strchr(unit, 'F') ? 'F' : 'C';
  if (request.humEntity[0]) goOn(fetchNumber(ip, request.humEntity, out.humidity, nullptr, 0), result);
  return result;
}

static HaStatus fetchPrinter(IPAddress ip, HaPrinter& out) {
  {
    JsonDocument doc;
    HaStatus s = fetchEntity(ip, request.printerEntity, NO_ATTRS, doc);
    if (s != HA_OK) return s;
    snprintf(out.state, sizeof(out.state), "%s", (const char*)doc["state"]);
  }
  if (!strcmp(out.state, "offline") || !strcmp(out.state, "unavailable")) return HA_OK;

  // Everything but the status is optional: a sensor can be disabled or renamed
  HaStatus ignored = HA_OK;
  char id[128];
  struct { HaPrinterField field; HaReading* reading; } const NUMBERS[] = {
      {HP_PROGRESS, &out.progress},
      {HP_REMAINING, &out.remaining},
      {HP_NOZZLE, &out.nozzle},
      {HP_BED, &out.bed}};
  for (const auto& n : NUMBERS) {
    if (!haPrinterEntity(request.printerEntity, n.field, id, sizeof(id))) return HA_OK;
    char unit[8] = "";
    if (!goOn(fetchNumber(ip, id, *n.reading, unit, sizeof(unit)), ignored)) return ignored;
    if (n.field == HP_REMAINING) n.reading->value = haToMinutes(n.reading->value, unit);
  }
  const HaPrinterField TEXTS[] = {HP_STAGE, HP_TASK};
  for (HaPrinterField field : TEXTS) {
    haPrinterEntity(request.printerEntity, field, id, sizeof(id));
    JsonDocument doc;
    if (!goOn(fetchEntity(ip, id, NO_ATTRS, doc), ignored)) return ignored;
    const char* text = doc["state"] | "";
    if (!strcmp(text, "unknown") || !strcmp(text, "unavailable")) text = "";
    if (field == HP_TASK) {
      haDisplayText(text, out.task, sizeof(out.task));
    } else if (strcmp(text, "printing") && strcmp(text, "idle") && strcmp(text, "offline")) {
      haDisplayText(text, out.stage, sizeof(out.stage));
      haHumanize(out.stage);
    }
  }
  return HA_OK;
}

static HaStatus fetchMedia(IPAddress ip, HaMedia& out) {
  static const char* const ATTRS[] = {
      "media_title",    "media_artist",   "media_series_title",        "app_name",
      "media_duration", "media_position", "media_position_updated_at", nullptr};
  JsonDocument doc;
  HaStatus s = fetchEntity(ip, request.mediaEntity, ATTRS, doc);
  if (s != HA_OK) return s;
  snprintf(out.state, sizeof(out.state), "%s", (const char*)doc["state"]);
  JsonObject a = doc["attributes"];
  const char* title = a["media_title"] | "";
  const char* artist = a["media_artist"] | "";
  if (!artist[0]) artist = a["media_series_title"] | "";
  if (!artist[0]) artist = a["app_name"] | "";
  haDisplayText(title, out.title, sizeof(out.title));
  haDisplayText(artist, out.artist, sizeof(out.artist));
  out.duration = a["media_duration"] | 0.0f;
  out.position = a["media_position"] | 0.0f;
  if (!strcmp(out.state, "playing")) {
    // The position is as old as the last update of the player
    int64_t age = (int64_t)time(nullptr) - haParseTime(a["media_position_updated_at"] | "");
    if (age > 0 && age < 86400) out.position += age;
  }
  if (!(out.duration > 0)) out.duration = 0;
  if (!(out.position > 0)) out.position = 0;
  if (out.duration && out.position > out.duration) out.position = out.duration;
  return HA_OK;
}

// A light that is unavailable has usually lost power at the wall switch, so
// only "on" counts as on. A light Home Assistant has never heard of is a typo
// and must not darken the display, so that counts as on too.
static HaStatus fetchLights(IPAddress ip, HaLights& out) {
  const char* list = request.lightEntities;
  char entity[80];
  HaStatus result = HA_OK;
  while ((list = haNextEntity(list, entity, sizeof(entity)))) {
    JsonDocument doc;
    if (!goOn(fetchEntity(ip, entity, NO_ATTRS, doc), result)) return result;
    if (!strcmp(doc["state"] | "", "on")) {
      out.anyOn = true;
      break;
    }
  }
  if (result == HA_NO_ENTITY) out.anyOn = true;
  return result;
}

template <typename T>
static void publish(T& shared, T& fresh, HaStatus status) {
  fresh.status = status;
  fresh.hasData = true;
  fresh.fetchedAt = millis();
  portENTER_CRITICAL(&haMux);
  if (requestGeneration == generation) {
    if (status == HA_OK || status == HA_NO_ENTITY) shared = fresh;
    else shared.status = status;  // keep the last values until they go stale
  }
  portEXIT_CRITICAL(&haMux);
}

static HaStatus fetchGroup(uint8_t group, IPAddress ip, HaStatus status) {
  bool reachable = status == HA_OK;
  switch (group) {
    case GROUP_ROOM: {
      HaData d = {};
      if (reachable) status = fetchRoom(ip, d);
      publish(room, d, status);
      break;
    }
    case GROUP_PRINTER: {
      HaPrinter d = {};
      if (reachable) status = fetchPrinter(ip, d);
      HaPrinter last = getHaPrinter();
      d.stateSince = last.hasData && !strcmp(last.state, d.state) ? last.stateSince : millis();
      publish(printer, d, status);
      break;
    }
    case GROUP_MEDIA: {
      HaMedia d = {};
      if (reachable) status = fetchMedia(ip, d);
      publish(media, d, status);
      break;
    }
    case GROUP_LIGHTS: {
      HaLights d = {};
      if (reachable) status = fetchLights(ip, d);
      publish(lights, d, status);
      break;
    }
  }
  return status;
}

static void haFetchTask(void*) {
  IPAddress ip;
  HaStatus server = resolveHost(request.host, ip) ? HA_OK : HA_NO_CONNECTION;
  for (uint8_t g = 0; g < GROUPS; g++) {
    if (!(requestGroups & (1 << g))) continue;
    HaStatus s = fetchGroup(g, ip, server);
    if (s != HA_OK) Serial.printf("Home Assistant: group %d status %d\n", g, s);
    // One failed login or connection settles it for the groups that follow
    if (s == HA_BAD_TOKEN || s == HA_NO_CONNECTION) server = s;
    nextDue[g] = millis() + (s == HA_OK || s == HA_NO_ENTITY ? GROUP_INTERVAL_MS[g] : HA_RETRY_MS);
  }
  if (server == HA_BAD_TOKEN)
    for (unsigned long& due : nextDue) due = millis() + HA_BAD_TOKEN_INTERVAL_MS;
  fetchBusy = false;
  vTaskDelete(nullptr);
}

void haLoop() {
  if (fetchBusy) return;
  const unsigned long now = millis();
  if (fetchKick) {
    fetchKick = false;
    for (unsigned long& due : nextDue) due = now;
  }
  // Nothing is drawn on a dark panel, and only the lights can wake it up again
  bool dark = isDisplayForcedOff() || getLastAppliedBrightness() == 0;
  const bool wanted[GROUPS] = {!dark && haRoomConfigured(), !dark && haPrinterConfigured(),
                               !dark && haMediaConfigured(),
                               haLightsReady(settings.ha) && sleepWindowOpen()};
  uint8_t groups = 0;
  for (uint8_t g = 0; g < GROUPS; g++)
    if (wanted[g] && (long)(now - nextDue[g]) >= 0) groups |= 1 << g;
  if (!groups || WiFi.status() != WL_CONNECTED) return;

  request = settings.ha;
  requestGroups = groups;
  requestGeneration = generation;
  fetchBusy = true;
  // Same priority as loop(), see weatherLoop()
  if (xTaskCreate(haFetchTask, "homeassistant", HA_TASK_STACK, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("Home Assistant fetch task not started, retrying");
    for (unsigned long& due : nextDue) due = now + HA_RETRY_MS;
    fetchBusy = false;
  }
}

void haSettingsChanged() {
  portENTER_CRITICAL(&haMux);
  generation++;
  room = {};
  printer = {};
  media = {};
  lights = {};
  portEXIT_CRITICAL(&haMux);
  fetchKick = true;
}
