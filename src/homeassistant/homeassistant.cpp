/*
 * SmallOLED-PCMonitor - Home Assistant Module
 *
 * One GET /api/states/<entity> per sensor. Plain HTTP on a bare WiFiClient for
 * the reasons given in weather.cpp; Home Assistant serves it on the local
 * network by default.
 */

#include "homeassistant.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <lwip/netdb.h>

#include "../config/config.h"

#define HA_FETCH_INTERVAL_MS (30UL * 1000UL)
// Every rejected login raises a notification in Home Assistant and counts
// towards its IP ban, so a refused token is not retried at the normal pace.
#define HA_BAD_TOKEN_INTERVAL_MS (60UL * 60UL * 1000UL)
#define HA_IDLE_POLL_MS 5000UL
#define HA_CONNECT_TIMEOUT_MS 5000
#define HA_TASK_STACK 8192

static HaData published = {};
static portMUX_TYPE haMux = portMUX_INITIALIZER_UNLOCKED;

// The task works on its own copy of the settings. loop() writes it only while
// no task runs. `generation` moves on every settings change, so a result that
// belongs to the previous settings is recognised and dropped.
static HaConfig request;
static uint32_t requestGeneration = 0;
static uint32_t generation = 0;

// fetchBusy is set by loop() before the task starts and cleared by the task
// last, after it has written waitFromMs and waitMs.
static volatile bool fetchBusy = false;
static bool fetchKick = false;
static volatile unsigned long waitFromMs = 0;
static volatile unsigned long waitMs = 0;  // 0: check now

bool haConfigured() { return haConfigReady(settings.ha); }

HaData getHaData() {
  portENTER_CRITICAL(&haMux);
  HaData copy = published;
  portEXIT_CRITICAL(&haMux);
  return copy;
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

// `unit` receives the last letter of the unit ('C' for "°C") when there is one
static HaStatus fetchState(IPAddress ip, const char* entity, HaReading& reading, char* unit) {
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
  filter["attributes"]["unit_of_measurement"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, client, DeserializationOption::Filter(filter))) return HA_BAD_REPLY;
  if (!doc["state"].is<const char*>()) return HA_BAD_REPLY;

  reading.valid = haParseNumber(doc["state"], &reading.value);
  const char* u = doc["attributes"]["unit_of_measurement"];
  if (unit && u && *u) *unit = u[strlen(u) - 1];
  return HA_OK;
}

// An unknown entity does not stop the other one from being shown; anything else
// that goes wrong would only go wrong again.
static HaStatus fetchAll(HaData& fresh) {
  IPAddress ip;
  if (!resolveHost(request.host, ip)) return HA_NO_CONNECTION;
  HaStatus result = HA_OK;
  if (request.tempEntity[0]) {
    char unit = 'C';
    HaStatus s = fetchState(ip, request.tempEntity, fresh.temp, &unit);
    fresh.tempUnit = unit == 'F' ? 'F' : 'C';
    if (s == HA_NO_ENTITY) result = s;
    else if (s != HA_OK) return s;
  }
  if (request.humEntity[0]) {
    HaStatus s = fetchState(ip, request.humEntity, fresh.humidity, nullptr);
    if (s == HA_NO_ENTITY) result = s;
    else if (s != HA_OK) return s;
  }
  return result;
}

static void haFetchTask(void*) {
  HaData fresh = {};
  HaStatus status = fetchAll(fresh);
  fresh.status = status;
  fresh.hasData = true;
  fresh.fetchedAt = millis();

  portENTER_CRITICAL(&haMux);
  if (requestGeneration == generation) {
    if (status == HA_OK || status == HA_NO_ENTITY) published = fresh;
    else published.status = status;  // keep the last readings until they go stale
  }
  portEXIT_CRITICAL(&haMux);
  Serial.printf("Home Assistant: status %d\n", status);

  waitFromMs = millis();
  waitMs = status == HA_BAD_TOKEN ? HA_BAD_TOKEN_INTERVAL_MS : HA_FETCH_INTERVAL_MS;
  fetchBusy = false;
  vTaskDelete(nullptr);
}

void haLoop() {
  if (fetchBusy) return;
  const unsigned long now = millis();
  if (fetchKick) {
    fetchKick = false;
    waitMs = 0;
  }
  if (now - waitFromMs < waitMs) return;
  if (!haConfigured() || !clockStyleInUse(HA_STYLE_ID) || WiFi.status() != WL_CONNECTED) {
    waitFromMs = now;
    waitMs = HA_IDLE_POLL_MS;
    return;
  }
  request = settings.ha;
  requestGeneration = generation;
  fetchBusy = true;
  // Same priority as loop(), see weatherLoop()
  if (xTaskCreate(haFetchTask, "homeassistant", HA_TASK_STACK, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("Home Assistant fetch task not started, retrying");
    fetchBusy = false;
    waitFromMs = now;
    waitMs = HA_FETCH_INTERVAL_MS;
  }
}

void haSettingsChanged() {
  portENTER_CRITICAL(&haMux);
  generation++;
  published = {};
  portEXIT_CRITICAL(&haMux);
  fetchKick = true;
}
