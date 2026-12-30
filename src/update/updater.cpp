/*
 * SmallOLED-PCMonitor - Updates from GitHub
 */

#include "updater.h"

#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <esp_https_ota.h>
#include <esp_ota_ops.h>

#include "../clocks/clocks.h"
#include "../config/config.h"
#include "update_version.h"

#ifndef DISPLAY_TYPE
#define DISPLAY_TYPE DEFAULT_DISPLAY_TYPE
#endif

#define CHECK_FIRST_MS (60UL * 1000UL)
#define CHECK_INTERVAL_MS (6UL * 60UL * 60UL * 1000UL)
#define CHECK_RETRY_MS (30UL * 60UL * 1000UL)
#define CONFIRM_MS (60UL * 1000UL)
#define CONFIRM_OFFLINE_MS (10UL * 60UL * 1000UL)
#define UPDATE_TASK_STACK 10240

#if CONFIG_IDF_TARGET_ESP32S3
#define UPDATE_CHIP "ESP32-S3"
#else
#define UPDATE_CHIP "ESP32-C3"
#endif
#if DISPLAY_TYPE == 2
#define UPDATE_PANEL "OLED_1.54inch"
#elif DISPLAY_TYPE == 1
#define UPDATE_PANEL "OLED_1.3inch"
#else
#define UPDATE_PANEL "OLED_0.96inch"
#endif

// The task owns everything here while taskBusy is set; loop() only reads
static volatile UpdateState state = UPDATE_IDLE;
static volatile bool taskBusy = false;
static volatile int progress = 0;
static volatile unsigned long checkedAt = 0;
static char latest[16] = "";
static char tried[16] = "";    // version of the last automatic install
static char error[48] = "";

static bool retried = false;  // the failure of the last task has been scheduled again
static unsigned long nextCheck = CHECK_FIRST_MS;

UpdateState updateState() { return state; }
const char* updateLatest() { return latest; }
const char* updateError() { return error; }
int updateProgress() { return progress; }
unsigned long updateCheckedAt() { return checkedAt; }
bool updateSkipped() { return tried[0] && !strcmp(tried, latest); }
const char* updateFileName() { return "OTA-" UPDATE_CHIP "-" UPDATE_PANEL ".bin"; }

// From ESP-IDF. Declared here because WiFiClientSecure ships a header of the same
// name that hides it.
extern "C" esp_err_t esp_crt_bundle_attach(void* conf);

// Weak hook of the Arduino core: without it every new firmware is declared good
// before it has run at all.
extern "C" bool verifyRollbackLater() { return true; }

void updateConfirm() {
  static bool done = false;
  if (done) return;
  done = true;
  esp_ota_mark_app_valid_cancel_rollback();
}

static void fail(const char* what) {
  snprintf(error, sizeof(error), "%s", what);
  state = UPDATE_FAILED;
  Serial.printf("Update: %s\n", what);
}

static esp_http_client_config_t httpConfig(const char* url) {
  esp_http_client_config_t c = {};
  c.url = url;
  c.timeout_ms = 15000;
  c.buffer_size = 2048;
  c.crt_bundle_attach = esp_crt_bundle_attach;  // verify against the built-in CA list
  return c;
}

static void check() {
  state = UPDATE_CHECKING;
  esp_http_client_config_t config = httpConfig(UPDATE_BASE_URL "version.txt");
  esp_http_client_handle_t client = esp_http_client_init(&config);
  char body[32] = "";
  int code = 0;
  if (client) {
    if (esp_http_client_open(client, 0) == ESP_OK) {
      esp_http_client_fetch_headers(client);
      code = esp_http_client_get_status_code(client);
      int n = esp_http_client_read_response(client, body, sizeof(body) - 1);
      body[n > 0 ? n : 0] = '\0';
    }
    esp_http_client_cleanup(client);
  }
  checkedAt = millis();
  int v[3];
  if (code != 200 || !parseVersion(body, v)) {
    char what[sizeof(error)];
    if (code == 200) snprintf(what, sizeof(what), "GitHub sent no version number");
    else if (code) snprintf(what, sizeof(what), "GitHub answered with error %d", code);
    else snprintf(what, sizeof(what), "Could not connect to GitHub");
    fail(what);
    return;
  }
  snprintf(latest, sizeof(latest), "%d.%d.%d", v[0], v[1], v[2]);
  error[0] = '\0';
  state = newerVersion(latest, FIRMWARE_VERSION) ? UPDATE_AVAILABLE : UPDATE_CURRENT;
}

static void install() {
  progress = 0;
  state = UPDATE_INSTALLING;
  char url[200];
  snprintf(url, sizeof(url), UPDATE_BASE_URL "v%s/%s", latest, updateFileName());

  esp_http_client_config_t http = httpConfig(url);
  esp_https_ota_config_t config = {};
  config.http_config = &http;
  esp_https_ota_handle_t ota = nullptr;
  if (esp_https_ota_begin(&config, &ota) != ESP_OK) return fail("Could not download the update");
  int size = esp_https_ota_get_image_size(ota);
  esp_err_t err;
  while ((err = esp_https_ota_perform(ota)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
    if (size > 0) progress = (int)(esp_https_ota_get_image_len_read(ota) * 100LL / size);
    vTaskDelay(1);
  }
  if (err != ESP_OK || !esp_https_ota_is_complete_data_received(ota)) {
    esp_https_ota_abort(ota);
    return fail("The download was interrupted");
  }
  // Checks the image's own checksum and that it is made for this chip
  if (esp_https_ota_finish(ota) != ESP_OK) return fail("The update file was refused");
  progress = 100;
  // If this version does not hold, the old one comes back and must not repeat
  // the attempt every night
  strcpy(tried, latest);
  Preferences prefs;
  if (prefs.begin("pcmonitor", false)) {
    prefs.putString("updTried", tried);
    prefs.end();
  }
  Serial.println("Update installed, restarting");
  delay(1000);
  ESP.restart();
}

static void updateTask(void* what) {
  if (what) install();
  else check();
  taskBusy = false;
  vTaskDelete(nullptr);
}

static void startTask(bool installing) {
  taskBusy = true;
  if (xTaskCreate(updateTask, "update", UPDATE_TASK_STACK, installing ? (void*)1 : nullptr, 1,
                  nullptr) != pdPASS)
    taskBusy = false;
}

static bool installNow = false;

void updateCheckNow() { nextCheck = millis(); }
void updateInstallNow() { installNow = true; }

void updateLoop() {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    Preferences prefs;
    if (prefs.begin("pcmonitor", true)) {
      prefs.getString("updTried", tried, sizeof(tried));
      prefs.end();
    }
  }

  const unsigned long now = millis();
  bool online = WiFi.status() == WL_CONNECTED;
  if ((online && now > CONFIRM_MS) || now > CONFIRM_OFFLINE_MS) updateConfirm();
  if (taskBusy || !online) return;

  if (installNow) {
    installNow = false;
    if (state == UPDATE_AVAILABLE) startTask(true);
    if (taskBusy) return;
  }

  if ((long)(now - nextCheck) >= 0) {
    nextCheck = now + CHECK_INTERVAL_MS;
    startTask(false);
    retried = false;
    return;
  }
  if (state == UPDATE_FAILED && !retried) {
    retried = true;
    nextCheck = now + CHECK_RETRY_MS;
  }

  struct tm t;
  if (state == UPDATE_AVAILABLE && settings.updateAuto && !updateSkipped() && peekLocalTime(&t) &&
      t.tm_hour == UPDATE_HOUR)
    startTask(true);
}
