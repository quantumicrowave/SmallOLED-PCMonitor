/*
 * SmallOLED-PCMonitor - MQTT
 *
 * esp-mqtt keeps the connection in a task of its own and reconnects by itself.
 * That task only takes messages in; everything they lead to happens in loop().
 * What this device publishes is sent without acknowledgement: all of it is
 * repeated after every reconnect, so nothing has to be kept for later.
 */

#include "mqtt.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <mqtt_client.h>

#include "../clocks/clock_globals.h"
#include "../clocks/clocks.h"
#include "../config/config.h"
#include "../config/settings.h"
#include "../display/display.h"
#include "../homeassistant/homeassistant.h"
#include "../screens/screens.h"
#include "../update/updater.h"

#define DISCOVERY "homeassistant"
#define MQTT_TASK_STACK 5120
#define MQTT_SETUP_STACK 5120
#define MQTT_OUT_BUFFER 1536         // the longest announcement in one piece
// The longest a write may hold up loop() on a connection that has just died
#define MQTT_NETWORK_TIMEOUT_MS 3000
#define MQTT_RECONNECT_MS 5000
// The broker of Home Assistant checks logins against its users, and repeated
// failures there raise notifications
#define MQTT_GAVE_UP_RETRY_MS (10UL * 60UL * 1000UL)
#define SAVE_DELAY_MS 3000

static const struct { uint8_t style; const char* name; } FACES[] = {
    {0, "Mario"},         {1, "Standard"},      {2, "Large"},         {3, "Space Invaders"},
    {5, "Arkanoid"},      {6, "Pac-Man"},       {7, "Snake"},         {8, "Tetris"},
    {10, "Asteroids"},    {11, "Dino Runner"},  {30, "Room"},         {14, "Weather"},
    {16, "TRON"},         {18, "Game of Life"}, {19, "Dragon Ball"},  {9, "Custom rotation"}};
static const struct { const char* id; const char* name; } SCREENS[] = {
    {"auto", "Automatic"}, {"clock", "Clock"}, {"printer", "3D printer"}, {"media", "Now playing"}};

static esp_mqtt_client_handle_t client = nullptr;
static MqttConfig broker = {};        // what `client` was made with
static MqttConfig wantedBroker = {};
static char node[24] = "";            // smalloled_a1b2c3: client id, topic and unique id prefix

// While set, the client belongs to the setup task
static volatile bool setupBusy = false;
static volatile bool connected = false;
static volatile bool announce = false;
static volatile MqttStatus status = MQTT_WAITING;
static bool brokerChanged = true;     // also at boot
static volatile bool gaveUp = false;  // for a while, after a refused login
static volatile unsigned long gaveUpAt = 0;

// ---------- Messages in: from the task of the client to loop() ----------

#define INBOX 8
struct Message {
  char what[12];     // the part between node and "set"
  char payload[116];
};
static Message inbox[INBOX];
static uint8_t inboxFirst = 0, inboxCount = 0;
static portMUX_TYPE inboxMux = portMUX_INITIALIZER_UNLOCKED;

static void take(const esp_mqtt_event_t* e) {
  if (e->current_data_offset || e->data_len != e->total_data_len || !e->topic) return;
  static const char BIRTH[] = DISCOVERY "/status";
  if (e->topic_len == (int)strlen(BIRTH) && !memcmp(e->topic, BIRTH, e->topic_len)) {
    if (e->data_len == 6 && !memcmp(e->data, "online", 6)) announce = true;  // Home Assistant restarted
    return;
  }
  // A command that was kept by the broker is not one from now
  int prefix = strlen(node) + 1, len = e->topic_len - prefix - 4;
  Message m = {};
  if (e->retain || len < 1 || len >= (int)sizeof(m.what) || e->data_len >= (int)sizeof(m.payload)) return;
  memcpy(m.what, e->topic + prefix, len);
  memcpy(m.payload, e->data, e->data_len);
  portENTER_CRITICAL(&inboxMux);
  if (inboxCount == INBOX) {  // the latest commands matter most
    inboxFirst = (inboxFirst + 1) % INBOX;
    inboxCount--;
  }
  inbox[(inboxFirst + inboxCount++) % INBOX] = m;
  portEXIT_CRITICAL(&inboxMux);
}

static bool nextMessage(Message& m) {
  portENTER_CRITICAL(&inboxMux);
  bool any = inboxCount;
  if (any) {
    m = inbox[inboxFirst];
    inboxFirst = (inboxFirst + 1) % INBOX;
    inboxCount--;
  }
  portEXIT_CRITICAL(&inboxMux);
  return any;
}

static void onEvent(void*, esp_event_base_t, int32_t id, void* data) {
  const esp_mqtt_event_t* e = (const esp_mqtt_event_t*)data;
  switch (id) {
    case MQTT_EVENT_CONNECTED: {
      char topic[40];
      snprintf(topic, sizeof(topic), "%s/+/set", node);
      esp_mqtt_client_subscribe(e->client, topic, 0);
      esp_mqtt_client_subscribe(e->client, DISCOVERY "/status", 0);
      status = MQTT_OK;
      announce = true;
      connected = true;
      Serial.println("MQTT: connected");
      break;
    }
    case MQTT_EVENT_DISCONNECTED:
      connected = false;
      if (status != MQTT_BAD_LOGIN) status = MQTT_NO_CONNECTION;
      break;
    case MQTT_EVENT_ERROR:
      if (e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        esp_mqtt_connect_return_code_t code = e->error_handle->connect_return_code;
        if (code == MQTT_CONNECTION_REFUSE_BAD_USERNAME || code == MQTT_CONNECTION_REFUSE_NOT_AUTHORIZED)
          status = MQTT_BAD_LOGIN;
      }
      break;
    case MQTT_EVENT_DATA:
      take(e);
      break;
    default:
      break;
  }
}

// ---------- Messages out ----------

static void send(const char* topic, const char* payload) {
  esp_mqtt_client_publish(client, topic, payload, 0, 0, 1);
}

static void sendState(const char* what, const char* payload) {
  char topic[40];
  snprintf(topic, sizeof(topic), "%s/%s", node, what);
  send(topic, payload);
}

// Remembers what was sent, so that only changes go out
template <size_t N>
static void sendIfNew(const char* what, const char* payload, char (&sent)[N]) {
  if (!strcmp(sent, payload)) return;
  snprintf(sent, N, "%s", payload);
  sendState(what, payload);
}

static char sentLight[72] = "", sentFace[20] = "", sentScreen[16] = "", sentUpdate[128] = "";

static const struct { const char* component; const char* object; } ENTITIES[] = {
    {"light", "light"}, {"select", "face"}, {"select", "screen"}, {"button", "next"}, {"update", "update"}};

static void discoveryTopic(char* out, size_t size, const char* component, const char* object) {
  snprintf(out, size, DISCOVERY "/%s/%s/%s/config", component, node, object);
}

static bool screenOffered(const char* id) {
  if (!strcmp(id, "printer")) return haPrinterConfigured();
  if (!strcmp(id, "media")) return haMediaConfigured();
  return true;
}

static void sendDiscovery() {
  for (const auto& entity : ENTITIES) {
    JsonDocument doc;
    const char* object = entity.object;
    doc["~"] = node;
    doc["unique_id"] = String(node) + "_" + object;
    doc["availability_topic"] = "~/status";
    doc["command_topic"] = String("~/") + object + "/set";
    if (strcmp(object, "next")) doc["state_topic"] = String("~/") + object;

    if (!strcmp(object, "light")) {
      doc["name"] = nullptr;  // the device itself
      doc["schema"] = "json";
      doc["supported_color_modes"].add("brightness");
      doc["icon"] = "mdi:clock-digital";
    } else if (!strcmp(object, "face")) {
      doc["name"] = "Clock face";
      doc["icon"] = "mdi:clock-outline";
      for (const auto& f : FACES) doc["options"].add(f.name);
    } else if (!strcmp(object, "screen")) {
      doc["name"] = "Screen";
      doc["icon"] = "mdi:monitor";
      for (const auto& s : SCREENS)
        if (screenOffered(s.id)) doc["options"].add(s.name);
    } else if (!strcmp(object, "next")) {
      doc["name"] = "Next screen";
      doc["icon"] = "mdi:skip-next";
    } else {
      doc["name"] = "Firmware";
      doc["device_class"] = "firmware";
      doc["entity_category"] = "config";
      doc["payload_install"] = "install";
    }

    JsonObject device = doc["device"].to<JsonObject>();
    device["identifiers"].add(node);
    device["name"] = settings.deviceName;
    device["manufacturer"] = "SmallOLED";
    device["model"] = ESP.getChipModel();
    device["sw_version"] = FIRMWARE_VERSION;
    device["configuration_url"] = "http://" + WiFi.localIP().toString();
    JsonObject origin = doc["origin"].to<JsonObject>();
    origin["name"] = "SmallOLED";
    origin["sw_version"] = FIRMWARE_VERSION;

    String json;
    serializeJson(doc, json);
    char topic[72];
    discoveryTopic(topic, sizeof(topic), entity.component, object);
    send(topic, json.c_str());
  }
}

// Takes the device out of Home Assistant and off the broker
static void sendRemoval() {
  for (const auto& entity : ENTITIES) {
    char topic[72];
    discoveryTopic(topic, sizeof(topic), entity.component, entity.object);
    send(topic, "");
    if (strcmp(entity.object, "next")) sendState(entity.object, "");
  }
  sendState("status", "");
}

static void sendStates() {
  char s[128];
  if (displaySwitchedOn())
    snprintf(s, sizeof(s), "{\"state\":\"ON\",\"color_mode\":\"brightness\",\"brightness\":%u}",
             settings.displayBrightness);
  else
    snprintf(s, sizeof(s), "{\"state\":\"OFF\"}");
  sendIfNew("light", s, sentLight);

  uint8_t style = settings.clockStyle == 4 ? 3 : settings.clockStyle;
  for (const auto& f : FACES)
    if (f.style == style) sendIfNew("face", f.name, sentFace);

  const char* pinned = pinnedScreenName();
  for (const auto& x : SCREENS)
    if (!strcmp(x.id, screenOffered(pinned) ? pinned : "auto")) sendIfNew("screen", x.name, sentScreen);

  // Without a check the newest known version is this one
  UpdateState u = updateState();
  bool newer = updateLatest()[0] && (u == UPDATE_AVAILABLE || u == UPDATE_INSTALLING);
  if (u == UPDATE_CHECKING || u == UPDATE_FAILED) {
    if (sentUpdate[0]) return;  // leave it as it was
  }
  int n = snprintf(s, sizeof(s), "{\"installed_version\":\"%s\",\"latest_version\":\"%s\"", FIRMWARE_VERSION,
                   newer ? updateLatest() : FIRMWARE_VERSION);
  if (u == UPDATE_INSTALLING)
    snprintf(s + n, sizeof(s) - n, ",\"in_progress\":true,\"update_percentage\":%d}", updateProgress() / 5 * 5);
  else
    snprintf(s + n, sizeof(s) - n, ",\"in_progress\":false,\"update_percentage\":null}");
  sendIfNew("update", s, sentUpdate);
}

// ---------- Commands ----------

static bool saveDisplay = false, saveStyle = false;
static unsigned long saveAt = 0;

void mqttSaveSoon() {
  saveDisplay = true;
  saveAt = millis() + SAVE_DELAY_MS;
}

// A slider sends many values, so flash is written once they stop
static void saveWhenQuiet() {
  if ((!saveDisplay && !saveStyle) || (long)(millis() - saveAt) < 0) return;
  if (saveDisplay) saveDisplayState();
  if (saveStyle) saveClockStyle();
  saveDisplay = saveStyle = false;
}

static void lightCommand(const char* payload) {
  JsonDocument doc;
  if (deserializeJson(doc, payload)) return;
  const char* state = doc["state"] | "";
  bool on = !strcmp(state, "ON");
  if (!on && strcmp(state, "OFF")) return;
  if (on && doc["brightness"].is<int>())
    settings.displayBrightness = sanitizeBrightnessValue(constrain(doc["brightness"].as<int>(), 1, 255));
  if (on && !settings.displayBrightness) settings.displayBrightness = 255;
  switchDisplay(on);
}

static void handle(const Message& m) {
  if (!strcmp(m.what, "light")) {
    lightCommand(m.payload);
  } else if (!strcmp(m.what, "face")) {
    for (const auto& f : FACES) {
      if (strcmp(f.name, m.payload)) continue;
      settings.clockStyle = f.style;
      resetClockAnimationState();
      nextDisplayUpdate = 0;
      saveStyle = true;
      saveAt = millis() + SAVE_DELAY_MS;
    }
  } else if (!strcmp(m.what, "screen")) {
    for (const auto& s : SCREENS)
      if (!strcmp(s.name, m.payload)) pinScreen(s.id);
  } else if (!strcmp(m.what, "next")) {
    pressScreenButton();
  } else if (!strcmp(m.what, "update")) {
    if (!strcmp(m.payload, "install")) updateInstallNow();
  }
}

// ---------- Connection ----------

bool mqttConfigured() { return settings.mqtt.host[0]; }
MqttStatus mqttStatus() { return status; }

void mqttAnnounce() { announce = true; }

void mqttSettingsChanged() {
  brokerChanged = true;
  // Not to find the panel dark if a broker is ever set up again
  if (!mqttConfigured()) settings.displayOn = true;
  refreshDisplayBrightnessNow();
}

// Stops the client and starts one for `wantedBroker`. Takes up to a few seconds,
// hence not in loop().
static void setupTask(void*) {
  if (client) {
    if (connected) {
      if (strcmp(broker.host, wantedBroker.host) || broker.port != wantedBroker.port) sendRemoval();
      else sendState("status", "offline");
    }
    // Refuses to stop when it cannot say goodbye on a connection that has just
    // died, and must not be freed while it still runs
    int tries = 0;
    while (esp_mqtt_client_stop(client) != ESP_OK && ++tries < 20) {
      esp_mqtt_client_disconnect(client);
      vTaskDelay(pdMS_TO_TICKS(500));
    }
    if (tries < 20) esp_mqtt_client_destroy(client);
    client = nullptr;
  }
  connected = false;
  if (wantedBroker.host[0] && !gaveUp) {
    broker = wantedBroker;
    status = MQTT_WAITING;
    char will[40];
    snprintf(will, sizeof(will), "%s/status", node);
    esp_mqtt_client_config_t c = {};  // the client makes its own copy
    c.host = broker.host;
    c.port = broker.port;
    c.transport = MQTT_TRANSPORT_OVER_TCP;
    c.client_id = node;
    if (broker.user[0]) {
      c.username = broker.user;
      c.password = broker.password;
    }
    c.lwt_topic = will;
    c.lwt_msg = "offline";
    c.lwt_retain = 1;
    c.keepalive = 30;
    c.buffer_size = 512;
    c.out_buffer_size = MQTT_OUT_BUFFER;
    c.task_stack = MQTT_TASK_STACK;
    c.network_timeout_ms = MQTT_NETWORK_TIMEOUT_MS;
    c.reconnect_timeout_ms = MQTT_RECONNECT_MS;
    client = esp_mqtt_client_init(&c);
    if (client) {
      esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, onEvent, nullptr);
      if (esp_mqtt_client_start(client) != ESP_OK) {
        esp_mqtt_client_destroy(client);
        client = nullptr;
      }
    }
    if (!client) {  // out of memory; again later
      status = MQTT_NO_CONNECTION;
      gaveUpAt = millis();
      gaveUp = true;
    }
  }
  setupBusy = false;
  vTaskDelete(nullptr);
}

static void startSetup() {
  wantedBroker = settings.mqtt;
  setupBusy = true;
  if (xTaskCreate(setupTask, "mqtt_setup", MQTT_SETUP_STACK, nullptr, 1, nullptr) != pdPASS) {
    setupBusy = false;
    brokerChanged = true;
  }
}

void mqttLoop() {
  saveWhenQuiet();
  if (setupBusy) return;
  if (gaveUp && millis() - gaveUpAt >= MQTT_GAVE_UP_RETRY_MS) brokerChanged = true;
  if (brokerChanged) {
    if (WiFi.status() != WL_CONNECTED && !client) return;
    if (!node[0]) {
      uint8_t mac[6];
      WiFi.macAddress(mac);
      snprintf(node, sizeof(node), "smalloled_%02x%02x%02x", mac[3], mac[4], mac[5]);
    }
    brokerChanged = gaveUp = false;
    if (client || mqttConfigured()) startSetup();
    return;
  }
  if (!client) return;
  if (status == MQTT_BAD_LOGIN) {
    gaveUp = true;
    gaveUpAt = millis();
    Serial.println("MQTT: login refused");
    startSetup();
    return;
  }

  Message m;
  while (nextMessage(m)) handle(m);

  if (!connected || WiFi.status() != WL_CONNECTED) return;
  if (announce) {
    announce = false;
    sentLight[0] = sentFace[0] = sentScreen[0] = sentUpdate[0] = '\0';
    sendDiscovery();
    sendStates();
    sendState("status", "online");
    return;
  }
  sendStates();
}
