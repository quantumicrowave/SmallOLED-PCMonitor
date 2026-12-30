/*
 * SmallOLED-PCMonitor - Web Server Module
 *
 * Web server handlers for configuration interface.
 * Extracted from PCMonitor_WifiPortal.cpp
 */

#include "web.h"
#include "../config/config.h"
#include "../config/settings.h"
#include "../network/network.h"
#include "../utils/utils.h"
#include "../clocks/clocks.h"
#include "../clocks/cycle_config.h"
#include "../display/display.h"
#include "../timezones.h"
#include "../weather/weather.h"
#include "../homeassistant/homeassistant.h"
#include "../homeassistant/ha_parse.h"
#include "../mqtt/mqtt.h"
#include "../screens/screens.h"
#include "../update/updater.h"
#include "web_pages.h"
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include <lwip/sockets.h>
#include <errno.h>

// True when the device is still on the original 4 MB partition table, whose OTA
// app slot is 0x140000 (1,310,720 B). Repartitioned devices have a larger slot
// (e.g. 0x1E0000), so the firmware-too-big-for-OTA warning only applies here.
static bool isLegacyOtaPartition() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  return running && running->size <= 0x140000; // <= 1,310,720 B
}

// ========== Web Server Object ==========
WebServer server(80);

#if VIZ_DEBUG_FB
extern float measuredFps;
#endif

// Any web page the user has open can make the browser send a form POST or a
// multipart upload here without a CORS preflight. A custom header or a JSON
// content type needs a preflight, which this server never answers, so only the
// device's own page (or a non-browser client) can get these requests through.
static bool fromOwnPage() {
 return server.header("X-SmallOLED") == "1";
}

static String clockValue(uint16_t minutes) {
 char s[8];
 snprintf(s, sizeof(s), "%02d:%02d", minutes / 60 % 24, minutes % 60);
 return s;
}

static String mqttAddress() {
 if (!settings.mqtt.host[0]) return "";
 return String(settings.mqtt.host) + ":" + String(settings.mqtt.port);
}

static String haAddress() {
 if (!settings.ha.host[0]) return "";
 return "http://" + String(settings.ha.host) + ":" + String(settings.ha.port);
}

static bool rejectForeign(bool jsonBodyOk = false) {
 if (fromOwnPage()) return false;
 if (jsonBodyOk && server.header("Content-Type").startsWith("application/json")) return false;
 server.send(403, "text/plain", "Forbidden: send the X-SmallOLED: 1 header");
 return true;
}

static bool otaAllowed = false;

// ========== Web Server Setup ==========
void setupWebServer() {
 server.on("/", handleRoot);
 server.on("/portal.css", HTTP_GET, handlePortalCss);
 server.on("/portal.js", HTTP_GET, handlePortalJs);
 server.on("/save", HTTP_POST, []() { if (!rejectForeign()) handleSave(); });
 server.on("/reset", HTTP_POST, []() { if (!rejectForeign()) handleReset(); });
 server.on("/api/info", HTTP_GET, handleDeviceInfo);
 server.on("/api/export", HTTP_GET, handleExportConfig);
 server.on("/api/import", HTTP_POST, []() { if (!rejectForeign(true)) handleImportConfig(); });
 server.on("/api/rename", HTTP_POST, handleRename);
 server.on("/api/ntptest", HTTP_GET, handleNtpTest);

 // Runtime control API (display power, mode, brightness, clock style, reboot)
 server.on("/api/status", HTTP_GET, handleStatus);
 server.on("/api/display/on", HTTP_GET, handleDisplayOn);
 server.on("/api/display/off", HTTP_GET, handleDisplayOff);
 server.on("/api/display/brightness", HTTP_GET, handleSetBrightness);
#if LED_PWM_ENABLED
 server.on("/api/led/on", HTTP_GET, handleLedOn);
 server.on("/api/led/off", HTTP_GET, handleLedOff);
 server.on("/api/led/brightness", HTTP_GET, handleLedBrightness);
#endif
#if VIZ_DEBUG_FB
 server.on("/api/debug/fb", HTTP_GET, handleDebugFramebuffer);
#endif
 server.on("/api/clock/style", HTTP_GET, handleSetClockStyle);
 server.on("/api/screen", HTTP_GET, handleSetScreen);
 server.on("/api/screen/next", HTTP_GET, handleNextScreen);
 server.on("/api/dragonball/demo", HTTP_GET, handleDragonBallDemo);
 server.on("/api/reboot", HTTP_GET, handleReboot);
 server.on("/api/update", HTTP_GET, handleUpdateStatus);
 server.on("/api/update/check", HTTP_POST, []() {
 if (rejectForeign()) return;
 updateCheckNow();
 server.send(200, "application/json", "{\"success\":true}");
 });

 // OTA Firmware Update handlers
 server.on("/update", HTTP_POST, []() {
 if (!otaAllowed) {
   server.send(403, "text/plain", updateState() == UPDATE_INSTALLING ? "An update is being installed already" : "Forbidden: send the X-SmallOLED: 1 header");
   return;
 }
 if (Update.hasError()) {
   // Surface the real reason (non-200 so the UI knows it failed). The common
   // case once the firmware outgrows an older default partition table is a
   // space error - point the user at the browser flasher, which writes the
   // partition table (full flash) and so repartitions to the larger slots.
   String msg = String("Update failed: ") + Update.errorString() +
                ". If this is a size/space error the firmware no longer fits this "
                "device's OTA partition - re-flash once via the browser flasher to repartition.";
   server.send(500, "text/plain", msg);
   return; // keep running the current firmware
 }
 server.send(200, "text/plain", "OK");
 delay(1000);
 ESP.restart();
 }, []() {
 HTTPUpload& upload = server.upload();
 // Not while the device is writing an update of its own to the same place
 if (upload.status == UPLOAD_FILE_START) otaAllowed = fromOwnPage() && updateState() != UPDATE_INSTALLING;
 if (!otaAllowed) return;
 if (upload.status == UPLOAD_FILE_START) {
 Serial.printf("Update: %s\n", upload.filename.c_str());
 if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { // Start with max available size
 Update.printError(Serial);
 }
 } else if (upload.status == UPLOAD_FILE_WRITE) {
 // The whole upload runs inside one handleClient() call: ~10 s on a good
 // link, past the 15 s task WDT when BLE shares the radio.
 esp_task_wdt_reset();
 if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
 Update.printError(Serial);
 }
 } else if (upload.status == UPLOAD_FILE_END) {
 if (Update.end(true)) { // true = set size to current progress
 Serial.printf("Update Success: %u bytes\nRebooting...\n", upload.totalSize);
 } else {
 Update.printError(Serial);
 }
 }
 });

 const char* headerKeys[] = {"X-SmallOLED", "Content-Type"};
 server.collectHeaders(headerKeys, 2);
 server.begin();
}

// API endpoint to return device info for app discovery
void handleDeviceInfo() {
 JsonDocument doc;
 doc["version"] = FIRMWARE_VERSION;
 doc["mac"] = WiFi.macAddress();
 doc["ip"] = WiFi.localIP().toString();
 doc["hostname"] = String(settings.deviceName) + ".local";
 doc["deviceName"] = settings.deviceName;
 doc["displayType"] = DISPLAY_TYPE;  // compile-time panel, not a stored setting
 doc["rssi"] = WiFi.RSSI();
 doc["uptime"] = millis() / 1000;
 doc["freeHeap"] = ESP.getFreeHeap();
 doc["resetReason"] = getResetReasonName();
 doc["model"] = "SmallOLED";

 String json;
 serializeJson(doc, json);
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", json);
}

// ========== Runtime Control API ==========
// All endpoints are GET (automation-friendly), unauthenticated, and runtime-only
// (no flash writes) so frequent toggling from automations doesn't wear the NVS.

// GET /api/status - report live display/mode state as JSON
void handleStatus() {
 JsonDocument doc;

 // Report what the panel is actually doing, not what the configured brightness
 // says: scheduled dimming can have driven it to 0 while displayBrightness is
 // still the daytime value.
 doc["displayOn"] = !isDisplayForcedOff() && getLastAppliedBrightness() > 0;
 doc["forcedOff"] = isDisplayForcedOff();
 doc["uptime"] = millis() / 1000;
 doc["brightness"] = (settings.displayBrightness * 100) / 255; // percent
 doc["clockStyle"] = settings.clockStyle;
 // Wake-ups the dim schedule refused to act on because a second check
 // disagreed. Non-zero means the device is being handed a wrong time (#59).
 doc["dimWakesIgnored"] = getSuppressedScheduleWakeCount();
 WeatherData weather = getWeather();
 doc["weatherValid"] = weather.valid;
 if (weather.valid) doc["weatherAgeSeconds"] = (millis() - weather.fetchedAt) / 1000;
 // Indexed by HaStatus
 static const char* const HA_STATUS[] = {"waiting", "ok", "no_connection", "bad_token", "unknown_entity", "bad_reply"};
 HaData room = getHaData();
 doc["haStatus"] = haRoomConfigured() ? HA_STATUS[room.status] : "not_configured";
 if (room.hasData) doc["haAgeSeconds"] = (millis() - room.fetchedAt) / 1000;
 doc["haPrinterStatus"] = haPrinterConfigured() ? HA_STATUS[getHaPrinter().status] : "not_configured";
 doc["haMediaStatus"] = haMediaConfigured() ? HA_STATUS[getHaMedia().status] : "not_configured";
 doc["haLightsStatus"] = haLightsReady(settings.ha) ? HA_STATUS[getHaLights().status] : "not_configured";
 static const char* const MQTT_STATUS[] = {"waiting", "ok", "no_connection", "bad_login"};  // by MqttStatus
 doc["mqttStatus"] = mqttConfigured() ? MQTT_STATUS[mqttStatus()] : "not_configured";
 doc["screen"] = activeScreenName();
 doc["sleepHours"] = sleepWindowOpen();
 doc["sleeping"] = sleepActive();
#if VIZ_DEBUG_FB
 doc["fps"] = measuredFps;
#endif

 String json;
 serializeJson(doc, json);
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", json);
}

// GET /api/display/on - turn the panel back on (restore normal/scheduled brightness)
void handleDisplayOn() {
 switchDisplay(true);
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", "{\"success\":true,\"displayOn\":true}");
}

// GET /api/display/off - hold the panel off (suppresses scheduled brightness re-applies)
void handleDisplayOff() {
 switchDisplay(false);
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", "{\"success\":true,\"displayOn\":false}");
}

// GET /api/display/brightness?value=0-100 - set brightness percentage
void handleSetBrightness() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 if (!server.hasArg("value")) {
   server.send(400, "application/json", "{\"error\":\"Missing value (0-100)\"}");
   return;
 }
 int value = server.arg("value").toInt();
 if (value < 0) value = 0;
 if (value > 100) value = 100;
 setDisplayBrightnessPercent((uint8_t)value);
 server.send(200, "application/json",
             "{\"success\":true,\"brightness\":" + String(value) + "}");
}

#if LED_PWM_ENABLED
// GET /api/led/on - turn the filament night light on at its stored brightness
void handleLedOn() {
 enableLED(true);
 saveLedState();
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json",
             "{\"success\":true,\"ledOn\":true,\"brightness\":" +
             String((settings.ledBrightness * 100) / 255) + "}");
}

// GET /api/led/off - turn the filament night light off
void handleLedOff() {
 enableLED(false);
 saveLedState();
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", "{\"success\":true,\"ledOn\":false}");
}

// GET /api/led/brightness?value=0-100 - set night light brightness; 0 turns it off
// Optional raw=1 takes the value as an 8-bit PWM duty (0-255) instead of a
// percentage, and save=0 applies it without touching flash. The config page
// uses both so dragging the slider dims the LED live without wearing out NVS;
// the form's Save button is what persists it.
void handleLedBrightness() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 if (!server.hasArg("value")) {
   server.send(400, "application/json", "{\"error\":\"Missing value (0-100)\"}");
   return;
 }
 bool raw = server.hasArg("raw") && server.arg("raw") != "0";
 int maxValue = raw ? 255 : 100;
 int value = server.arg("value").toInt();
 if (value < 0) value = 0;
 if (value > maxValue) value = maxValue;
 settings.ledBrightness = raw ? (uint8_t)value : (uint8_t)((value * 255) / 100);
 settings.ledEnabled = settings.ledBrightness > 0;
 setLEDBrightness(settings.ledBrightness);
 if (!server.hasArg("save") || server.arg("save") != "0") saveLedState();
 server.send(200, "application/json",
             "{\"success\":true,\"ledOn\":" +
             String(settings.ledEnabled ? "true" : "false") +
             ",\"brightness\":" + String((settings.ledBrightness * 100) / 255) + "}");
}
#endif

#if VIZ_DEBUG_FB
// GET /api/debug/fb - dump the 1-bit framebuffer as a PBM (P4) image.
// Development aid for checking what the panel actually renders; compiled out
// unless -DVIZ_DEBUG_FB=1 is passed. Never enable in a release build.
void handleDebugFramebuffer() {
 uint8_t *fb = display.getBuffer();
 if (!fb) {
   server.send(500, "text/plain", "no framebuffer");
   return;
 }
 // The panel buffer is page-major (8 rows per byte, LSB = topmost row of the
 // page); PBM wants row-major MSB-first, so transpose rather than dump raw.
 static uint8_t rows[SCREEN_HEIGHT * (SCREEN_WIDTH / 8)];
 memset(rows, 0, sizeof(rows));
 for (int y = 0; y < SCREEN_HEIGHT; y++) {
   for (int x = 0; x < SCREEN_WIDTH; x++) {
     if (fb[x + (y / 8) * SCREEN_WIDTH] & (1 << (y & 7))) {
       rows[y * (SCREEN_WIDTH / 8) + (x >> 3)] |= 0x80 >> (x & 7);
     }
   }
 }
 char header[32];
 int hlen = snprintf(header, sizeof(header), "P4%c%d %d%c", '\n', SCREEN_WIDTH,
                     SCREEN_HEIGHT, '\n');
 server.setContentLength(hlen + sizeof(rows));
 server.send(200, "image/x-portable-bitmap", "");
 server.sendContent(header, hlen);
 server.sendContent((const char *)rows, sizeof(rows));
}
#endif

// GET /api/screen/next - one press of the button: wake a dark display, otherwise
// move on. Meant for a wireless button that Home Assistant handles.
void handleNextScreen() {
 pressScreenButton();
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json",
             String("{\"success\":true,\"screen\":\"") + activeScreenName() + "\"}");
}

// GET /api/screen?name=clock|printer|media|auto - show one screen for the
// configured hold time, or return to the automatic choice.
void handleSetScreen() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 if (!selectScreen(server.arg("name").c_str())) {
   server.send(400, "application/json", "{\"error\":\"name must be clock, printer, media or auto, and set up\"}");
   return;
 }
 server.send(200, "application/json",
             String("{\"success\":true,\"screen\":\"") + activeScreenName() + "\"}");
}

// GET /api/clock/style?id=<style> - switch the active clock animation.
// Ids are a sparse set (see CLOCK_STYLES in main.cpp), not a range.
void handleSetClockStyle() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 if (!server.hasArg("id")) {
   server.send(400, "application/json", "{\"error\":\"Missing id\"}");
   return;
 }
 int id = server.arg("id").toInt();
 if (id < 0 || id > 255 || !isValidClockStyle((uint8_t)id)) {
   server.send(400, "application/json", "{\"error\":\"unknown clock style id\"}");
   return;
 }
 settings.clockStyle = (uint8_t)id;
 resetClockAnimationState();
 server.send(200, "application/json",
             "{\"success\":true,\"clockStyle\":" + String(id) + "}");
}

// GET /api/dragonball/demo[?act=N|?stop=1] - unlisted showcase for the Dragon
// Ball clock. Switches to it (not saved) and the clock screen, then plays every
// act in turn - idle tricks, fights, Genki Dama, Shenron, the Kamehameha shot
// and the Super Saiyan change, the last two replayed on the digits showing.
// act=N plays just one; stop=1 ends the run. When the run ends the previous
// style and display mode come back.
void handleDragonBallDemo() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 int only = -1;
 if (server.hasArg("act")) only = server.arg("act").toInt();
 if (server.hasArg("stop")) only = -2;
 int prevStyle = settings.clockStyle;
 if (only != -2) {
   if (settings.clockStyle != 19) {
     settings.clockStyle = 19;
     resetClockAnimationState();
   }
 }
 dragonBallStartDemo(only, prevStyle);
 server.send(200, "application/json",
             "{\"success\":true,\"acts\":" + String(dragonBallDemoActs()) + "}");
}

// GET /api/update - what the device knows about updates on GitHub
void handleUpdateStatus() {
 // Indexed by UpdateState
 static const char* const STATES[] = {"idle", "checking", "current", "available", "installing", "failed"};
 JsonDocument doc;
 doc["version"] = FIRMWARE_VERSION;
 doc["state"] = STATES[updateState()];
 doc["latest"] = updateLatest();
 doc["error"] = updateError();
 doc["progress"] = updateProgress();
 doc["auto"] = settings.updateAuto;
 doc["skipped"] = updateSkipped();
 if (updateCheckedAt()) doc["checkedSeconds"] = (millis() - updateCheckedAt()) / 1000;
 String json;
 serializeJson(doc, json);
 server.send(200, "application/json", json);
}

// GET /api/reboot - soft restart (non-destructive, unlike /reset which wipes config)
void handleReboot() {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", "{\"success\":true,\"message\":\"Rebooting\"}");
 delay(500);
 updateConfirm();
 ESP.restart();
}

void handleRename() {
 server.sendHeader("Access-Control-Allow-Origin", "*");

 if (!server.hasArg("plain")) {
   server.send(400, "application/json", "{\"error\":\"Missing body\"}");
   return;
 }

 JsonDocument doc;
 DeserializationError error = deserializeJson(doc, server.arg("plain"));
 if (error) {
   server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
   return;
 }

 const char* name = doc["name"];
 if (!name || strlen(name) == 0 || strlen(name) > 31) {
   server.send(400, "application/json", "{\"error\":\"Name must be 1-31 characters\"}");
   return;
 }

 // Validate: letters, numbers, hyphens only, must start with letter
 bool valid = isalpha(name[0]);
 for (unsigned int i = 0; valid && i < strlen(name); i++) {
   if (!isalnum(name[i]) && name[i] != '-') valid = false;
 }
 if (!valid) {
   server.send(400, "application/json", "{\"error\":\"Invalid name. Use letters, numbers, hyphens. Must start with a letter.\"}");
   return;
 }

 safeCopyString(settings.deviceName, name, sizeof(settings.deviceName));
 saveSettings();
 initMDNS();

 server.send(200, "application/json", "{\"success\":true,\"name\":\"" + String(settings.deviceName) + "\"}");
}

// ========== Config Page (streamed PROGMEM template) ==========
// The full HTML config page lives in web_pages.h as PAGE_HTML[] (flash).
// resolvePlaceholder() supplies the dynamic values for each %TOKEN%, and
// streamTemplate() walks the template emitting it through a single small
// buffer. Peak heap during a page render is ~2 KB plus the largest single
// placeholder value, instead of the whole ~58 KB page as one String.

// Resolve a single %NAME% placeholder. Returns false for unknown names so the
// streamer leaves the literal text untouched.
// The option every clock style has, with what it looks like there
static String readingsCheckbox(int style) {
  const char* how = "";
  switch (style) {
    case 0: how = "Mario knocks the date over to them and back, about half a minute each."; break;
    case 1: how = "On the last line; the day moves up beside the date."; break;
    case 2: how = "In large digits between the time and the date."; break;
    case 3: how = "On the shields above the ship."; break;
    case 5: how = "The ball flips the date over to them and back."; break;
    case 6: how = "In place of the pellets: he eats them and they grow back."; break;
    case 7: how = "They count up like a score when it eats. With the date on, the two take turns."; break;
    case 8: how = "Built from dots above the time. With the date on, the two take turns."; break;
    case 10: how = "On two big rocks."; break;
    case 11: how = "On the clouds. With the date on, that is on a cloud too."; break;
    case 14: how = "In a house beside the weather outside, or on the bottom line of the forecast layouts."; break;
    case 16: how = "Drawn on the arena floor; the time moves up for them."; break;
    case 18: how = "They dissolve and grow back. With the date on, the two take turns."; break;
    case 19: how = "Measured by a scouter while Goku is on his own."; break;
  }
  String s = R"TP(<label class="check-row standalone" style="margin-top:12px"><input type="checkbox" name="readings)TP";
  s += String(style) + "\" id=\"readings" + String(style) + "\"";
  if (settings.readingStyles >> style & 1) s += " checked";
  s += R"TP(><span class="check-box" aria-hidden="true"></span><span class="check-text"><strong>Room temperature and humidity</strong><span class="ct-hint">)TP";
  s += how;
  if (!haRoomConfigured()) s += " Needs the room sensors on the Home Assistant page.";
  s += " Default off.</span></span></label>";
  return s;
}

static bool resolvePlaceholder(const char* n, String& out) {
  // --- Header / identity ---
  if (!strcmp(n, "VER")) { out = String(FIRMWARE_VERSION); return true; }
  if (!strcmp(n, "IP")) { out = WiFi.localIP().toString(); return true; }
  if (!strcmp(n, "BUILT")) { out = String(__DATE__); return true; }
  if (!strcmp(n, "ASSETVER")) {
    String s = String(__DATE__) + __TIME__;
    s.replace(" ", ""); s.replace(":", ""); // alnum only -> safe in a query string
    out = s; return true;
  }
  if (!strcmp(n, "HEAP")) { out = String(ESP.getFreeHeap() / 1024.0, 1); return true; }
  if (!strcmp(n, "CHIPMODEL")) { out = ESP.getChipModel(); return true; }
  if (!strcmp(n, "DISPLAYMODEL")) {
    out = (DISPLAY_TYPE == 2) ? "CH1116" : (DISPLAY_TYPE == 1) ? "SH1106" : "SSD1306";
    return true;
  }
  // Hides the OTA partition-limit warning on already-repartitioned devices.
  if (!strcmp(n, "OTAWARNSTYLE")) {
    out = isLegacyOtaPartition() ? "" : "display:none";
    return true;
  }

  // --- Brightness help text and minimum (depend on touch-button presence) ---
  if (!strcmp(n, "MINBRIGHT")) { out = String(isZeroBrightnessAllowed() ? 0 : 1); return true; }
  if (!strcmp(n, "HELP_DISPBRIGHT")) {
    out = isZeroBrightnessAllowed()
        ? "Brightness control (0-100%). Set to 0% to turn the OLED off, then tap the touch button to wake it for 10 seconds."
        : "Brightness control (0-100%). This build has no touch button, so the minimum brightness is 1%.";
    return true;
  }
  if (!strcmp(n, "HELP_DIMBRIGHT")) {
    out = isZeroBrightnessAllowed()
        ? "At 0% the display is off all night, lights or not. A press of the button wakes it for 10 seconds."
        : "This build has no touch button, so the minimum brightness is 1%.";
    return true;
  }

  // --- Timezone region dropdown ---
  if (!strcmp(n, "OPT_TZ")) {
    size_t tzCount;
    const TimezoneRegion* regions = getSupportedTimezones(&tzCount);
    out += "<option value=\"\">-- Select Region --</option>\n";
    // Listed by UTC offset (stable), so zones appended to the database for
    // index stability still sit next to their neighbours.
    uint8_t order[256];
    if (tzCount > sizeof(order)) tzCount = sizeof(order);
    for (size_t k = 0; k < tzCount; k++) {
      size_t j = k;
      while (j > 0 && regions[order[j - 1]].gmtOffsetMinutes > regions[k].gmtOffsetMinutes) {
        order[j] = order[j - 1];
        j--;
      }
      order[j] = (uint8_t)k;
    }
    for (size_t k = 0; k < tzCount; k++) {
      size_t i = order[k];
      bool isSelected = (settings.timezoneIndex < 255) ? (i == settings.timezoneIndex)
                                                       : (strcmp(settings.timezoneString, regions[i].posixString) == 0);
      // Prefix each option with its UTC offset so users can find their zone by
      // number (e.g. "(UTC+03:30) Iran ..."). Display only - the option value
      // stays the array index, so saved timezoneIndex values are unaffected.
      int off = regions[i].gmtOffsetMinutes;
      int absOff = off < 0 ? -off : off;
      char pfx[16];
      snprintf(pfx, sizeof(pfx), "(UTC%c%02d:%02d) ", off < 0 ? '-' : '+', absOff / 60, absOff % 60);
      out += "<option value=\"" + String(i) + "\"" + (isSelected ? " selected" : "") + ">" + String(pfx) + String(regions[i].name) + "</option>\n";
    }
    return true;
  }

  // --- LED night-light slider (only present when the feature is compiled in) ---
  if (!strcmp(n, "LED_SLIDER")) {
#if LED_PWM_ENABLED
    out = R"LED(<div class="field" style="margin-top:16px"><label class="field-label" for="ledBrightness">LED night light</label><div class="range-row"><input type="range" name="ledBrightness" id="ledBrightness" min="0" max="255" step="5" value=")LED" + String(settings.ledBrightness) + R"LED(" data-pct="1"><span class="range-val" data-for="ledBrightness">)LED" + String((settings.ledBrightness * 100) / 255) + R"LED(%</span></div><p class="field-hint">Optional LED night light (0-100%). Toggle via touch-button long press (hold 1s). Requires a connected LED.</p></div>)LED";
#endif
    return true; // resolved to "" when LED is disabled, so the slider is omitted
  }

  // --- Touch button pin selector (only when the touch button is compiled in) ---
  if (!strcmp(n, "TOUCH_PIN_CARD")) {
#if TOUCH_BUTTON_ENABLED
    String opts;
    for (int pin = 0; pin <= TOUCH_PIN_MAX; pin++) {
      if (!isValidTouchPin(pin)) continue;
      const char* note = touchPinNote(pin);
      opts += "<option value=\"" + String(pin) + "\"" +
              (settings.touchButtonPin == pin ? " selected" : "") + ">GPIO " + String(pin);
      if (pin == TOUCH_BUTTON_PIN) opts += " (default)";
      if (*note) opts += " - " + String(note);
      opts += "</option>";
    }
    out = R"TP(<div class="card"><h2 class="card-title">Touch button</h2><div class="field" style="margin-bottom:0"><label class="field-label" for="touchButtonPin">TTP223 signal pin</label><div class="select-wrap"><select name="touchButtonPin" id="touchButtonPin">)TP" + opts +
          R"TP(</select></div><p class="field-hint">GPIO the touch sensor's SIG line is wired to. Pins used by the flash, the display bus, the USB port and the LED output are not listed. A pin marked <strong>strapping</strong> is read at power-up, so a sensor idling the wrong way can stop the board booting; <strong>UART0</strong> pins cost the serial console. Takes effect on save, no restart needed.</p></div></div>)TP";
#endif
    return true; // resolves to "" without a touch button, hiding the card
  }

  // --- Per-setting placeholders (auto-generated, see gen_template.py) ---
  if (!strcmp(n, "V_CYCLECONFIG")) { out = settings.cycleConfig; return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_0")) { out = String(settings.clockStyle == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_1")) { out = String(settings.clockStyle == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_2")) { out = String(settings.clockStyle == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_3")) { out = String(settings.clockStyle == 3 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_5")) { out = String(settings.clockStyle == 5 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_6")) { out = String(settings.clockStyle == 6 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_7")) { out = String(settings.clockStyle == 7 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_8")) { out = String(settings.clockStyle == 8 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_9")) { out = String(settings.clockStyle == 9 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_10")) { out = String(settings.clockStyle == 10 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_11")) { out = String(settings.clockStyle == 11 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_16")) { out = String(settings.clockStyle == 16 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_14")) { out = String(settings.clockStyle == 14 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_18")) { out = String(settings.clockStyle == 18 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_19")) { out = String(settings.clockStyle == 19 ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_0")) { out = String(settings.clockStyle == 0 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_MARIOBOUNCEHEIGHT")) { out = String(settings.marioBounceHeight); return true; }
  if (!strcmp(n, "F_MARIOBOUNCEHEIGHT")) { out = String(settings.marioBounceHeight / 10.0, 1); return true; }
  if (!strcmp(n, "V_MARIOBOUNCESPEED")) { out = String(settings.marioBounceSpeed); return true; }
  if (!strcmp(n, "F_MARIOBOUNCESPEED")) { out = String(settings.marioBounceSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_MARIOWALKSPEED")) { out = String(settings.marioWalkSpeed); return true; }
  if (!strcmp(n, "F_MARIOWALKSPEED")) { out = String(settings.marioWalkSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "CHK_MARIOSMOOTHANIMATION")) { out = String(settings.marioSmoothAnimation ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_MARIOIDLEENCOUNTERS")) { out = String(settings.marioIdleEncounters ? "checked" : ""); return true; }
  if (!strcmp(n, "DSP_MARIOIDLEENCOUNTERS")) { out = String(settings.marioIdleEncounters ? "block" : "none"); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERFREQ_0")) { out = String(settings.marioEncounterFreq == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERFREQ_1")) { out = String(settings.marioEncounterFreq == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERFREQ_2")) { out = String(settings.marioEncounterFreq == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERFREQ_3")) { out = String(settings.marioEncounterFreq == 3 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERSPEED_0")) { out = String(settings.marioEncounterSpeed == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERSPEED_1")) { out = String(settings.marioEncounterSpeed == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_MARIOENCOUNTERSPEED_2")) { out = String(settings.marioEncounterSpeed == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_5")) { out = String(settings.clockStyle == 5 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_PONGBALLSPEED")) { out = String(settings.pongBallSpeed); return true; }
  if (!strcmp(n, "V_PONGBOUNCESTRENGTH")) { out = String(settings.pongBounceStrength); return true; }
  if (!strcmp(n, "F_PONGBOUNCESTRENGTH")) { out = String(settings.pongBounceStrength / 10.0, 1); return true; }
  if (!strcmp(n, "V_PONGBOUNCEDAMPING")) { out = String(settings.pongBounceDamping); return true; }
  if (!strcmp(n, "F2_PONGBOUNCEDAMPING")) { out = String(settings.pongBounceDamping / 100.0, 2); return true; }
  if (!strcmp(n, "V_PONGPADDLEWIDTH")) { out = String(settings.pongPaddleWidth); return true; }
  if (!strcmp(n, "CHK_PONGHORIZONTALBOUNCE")) { out = String(settings.pongHorizontalBounce ? "checked" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_6")) { out = String(settings.clockStyle == 6 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_PACMANSPEED")) { out = String(settings.pacmanSpeed); return true; }
  if (!strcmp(n, "F_PACMANSPEED")) { out = String(settings.pacmanSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_PACMANEATINGSPEED")) { out = String(settings.pacmanEatingSpeed); return true; }
  if (!strcmp(n, "F_PACMANEATINGSPEED")) { out = String(settings.pacmanEatingSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_PACMANMOUTHSPEED")) { out = String(settings.pacmanMouthSpeed); return true; }
  if (!strcmp(n, "F_PACMANMOUTHSPEED")) { out = String(settings.pacmanMouthSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_PACMANPELLETCOUNT")) { out = String(settings.pacmanPelletCount); return true; }
  if (!strcmp(n, "CHK_PACMANPELLETRANDOMSPACING")) { out = String(settings.pacmanPelletRandomSpacing ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_PACMANBOUNCEENABLED")) { out = String(settings.pacmanBounceEnabled ? "checked" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_34")) { out = String((settings.clockStyle == 3 || settings.clockStyle == 4) ? "block" : "none"); return true; }
  if (!strcmp(n, "SEL_SPACECHARACTERTYPE_0")) { out = String(settings.spaceCharacterType == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_SPACECHARACTERTYPE_1")) { out = String(settings.spaceCharacterType == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "V_SPACEPATROLSPEED")) { out = String(settings.spacePatrolSpeed); return true; }
  if (!strcmp(n, "F_SPACEPATROLSPEED")) { out = String(settings.spacePatrolSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_SPACEATTACKSPEED")) { out = String(settings.spaceAttackSpeed); return true; }
  if (!strcmp(n, "F_SPACEATTACKSPEED")) { out = String(settings.spaceAttackSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_SPACELASERSPEED")) { out = String(settings.spaceLaserSpeed); return true; }
  if (!strcmp(n, "F_SPACELASERSPEED")) { out = String(settings.spaceLaserSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_SPACEEXPLOSIONGRAVITY")) { out = String(settings.spaceExplosionGravity); return true; }
  if (!strcmp(n, "F_SPACEEXPLOSIONGRAVITY")) { out = String(settings.spaceExplosionGravity / 10.0, 1); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_7")) { out = String(settings.clockStyle == 7 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_SNAKESPEED")) { out = String(settings.snakeSpeed); return true; }
  if (!strcmp(n, "F_SNAKESPEED")) { out = String(settings.snakeSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_SNAKELENGTH")) { out = String(settings.snakeLength); return true; }
  if (!strcmp(n, "CHK_SNAKEWALLBORDER")) { out = String(settings.snakeWallBorder ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_SNAKESHOWDATE")) { out = String(settings.snakeShowDate ? "checked" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_8")) { out = String(settings.clockStyle == 8 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_TETRISFALLSPEED")) { out = String(settings.tetrisFallSpeed); return true; }
  if (!strcmp(n, "F_TETRISFALLSPEED")) { out = String(settings.tetrisFallSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "SEL_TETRISBLOCKSTYLE_0")) { out = String(settings.tetrisBlockStyle == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISBLOCKSTYLE_1")) { out = String(settings.tetrisBlockStyle == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_TETRISIDLETUMBLE")) { out = String(settings.tetrisIdleTumble ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_TETRISDIGITBOUNCE")) { out = String(settings.tetrisDigitBounce ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_TETRISSMOOTHGAME")) { out = String(settings.tetrisSmoothGame ? "checked" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISANIMSTYLE_0")) { out = String(settings.tetrisAnimStyle == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISANIMSTYLE_1")) { out = String(settings.tetrisAnimStyle == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "V_TETRISDOTSPEED")) { out = String(settings.tetrisDotSpeed); return true; }
  if (!strcmp(n, "F_TETRISDOTSPEED")) { out = String(settings.tetrisDotSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "SEL_TETRISDOTORDER_0")) { out = String(settings.tetrisDotOrder == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISDOTORDER_1")) { out = String(settings.tetrisDotOrder == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_TETRISSHOWDATE")) { out = String(settings.tetrisShowDate ? "checked" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISDATEPOSITION_0")) { out = String(settings.tetrisDatePosition == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_TETRISDATEPOSITION_1")) { out = String(settings.tetrisDatePosition == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_10")) { out = String(settings.clockStyle == 10 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_ASTEROIDSSHIPSPEED")) { out = String(settings.asteroidsShipSpeed); return true; }
  if (!strcmp(n, "F_ASTEROIDSSHIPSPEED")) { out = String(settings.asteroidsShipSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "V_ASTEROIDSROCKCOUNT")) { out = String(settings.asteroidsRockCount); return true; }
  if (!strcmp(n, "V_ASTEROIDSROCKSPEED")) { out = String(settings.asteroidsRockSpeed); return true; }
  if (!strcmp(n, "F_ASTEROIDSROCKSPEED")) { out = String(settings.asteroidsRockSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "CHK_ASTEROIDSSHOWDATE")) { out = String(settings.asteroidsShowDate ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_ASTEROIDSTRANSPARENT")) { out = String(settings.asteroidsTransparent ? "checked" : ""); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_11")) { out = String(settings.clockStyle == 11 ? "block" : "none"); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_16")) { out = String(settings.clockStyle == 16 ? "block" : "none"); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_18")) { out = String(settings.clockStyle == 18 ? "block" : "none"); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_19")) { out = String(settings.clockStyle == 19 ? "block" : "none"); return true; }
  if (!strcmp(n, "DSP_CLOCKSTYLE_14")) { out = String(settings.clockStyle == 14 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_HAURL")) { out = haAddress(); return true; }
  if (!strcmp(n, "V_HATEMP")) { out = settings.ha.tempEntity; return true; }
  if (!strcmp(n, "V_HAHUM")) { out = settings.ha.humEntity; return true; }
  if (!strcmp(n, "V_HAPRINTER")) { out = settings.ha.printerEntity; return true; }
  if (!strcmp(n, "V_HAMEDIA")) { out = settings.ha.mediaEntity; return true; }
  if (!strcmp(n, "V_HALIGHTS")) { out = settings.ha.lightEntities; out.replace(",", ", "); return true; }
  if (!strcmp(n, "SEL_CLOCKSTYLE_30")) { out = settings.clockStyle == 30 ? "selected" : ""; return true; }
  if (!strncmp(n, "READINGS_", 9)) { out = readingsCheckbox(atoi(n + 9)); return true; }
  if (!strcmp(n, "CHK_PRINTERAUTO")) { out = settings.printerAuto ? "checked" : ""; return true; }
  if (!strcmp(n, "CHK_MEDIAAUTO")) { out = settings.mediaAuto ? "checked" : ""; return true; }
  if (!strcmp(n, "SEL_BUTTONSTYLES_0")) { out = settings.buttonStyles ? "" : "selected"; return true; }
  if (!strcmp(n, "SEL_BUTTONSTYLES_1")) { out = settings.buttonStyles ? "selected" : ""; return true; }
  if (!strcmp(n, "V_SCREENHOLD")) { out = String(settings.screenHold); return true; }
  if (!strcmp(n, "CHK_UPDATEAUTO")) { out = settings.updateAuto ? "checked" : ""; return true; }
  if (!strcmp(n, "UPDATE_BASE")) { out = UPDATE_BASE_URL; return true; }
  if (!strcmp(n, "UPDATE_FILE")) { out = updateFileName(); return true; }
  if (!strcmp(n, "CHK_NIGHTENABLED")) { out = settings.nightEnabled ? "checked" : ""; return true; }
  if (!strcmp(n, "V_NIGHTSTART")) { out = clockValue(settings.nightStart); return true; }
  if (!strcmp(n, "V_NIGHTEND")) { out = clockValue(settings.nightEnd); return true; }
  if (!strcmp(n, "V_MQTTADDRESS")) { out = mqttAddress(); return true; }
  if (!strcmp(n, "V_MQTTUSER")) { out = settings.mqtt.user; return true; }
  if (!strcmp(n, "P_MQTTPASS")) { out = settings.mqtt.password[0] ? "Saved - leave empty to keep it" : ""; return true; }
  if (!strcmp(n, "P_HATOKEN")) { out = settings.ha.token[0] ? "Saved - leave empty to keep it" : "Paste the token here"; return true; }
  if (!strcmp(n, "V_WEATHERLAT")) { out = weatherConfigured() ? String(settings.weatherLat, 4) : String(""); return true; }
  if (!strcmp(n, "V_WEATHERLON")) { out = weatherConfigured() ? String(settings.weatherLon, 4) : String(""); return true; }
  if (!strcmp(n, "CHK_WEATHERF")) { out = String(settings.weatherUseFahrenheit ? "checked" : ""); return true; }
  if (!strncmp(n, "SEL_WEATHERLAY_", 15)) { out = String(settings.weatherLayout == atoi(n + 15) ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_DRAGONIDLETRICKS")) { out = String(settings.dragonIdleTricks ? "checked" : ""); return true; }
  if (!strcmp(n, "SEL_TRONBIKESTYLE_0")) { out = String(settings.tronBikeStyle == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_TRONBIKESTYLE_1")) { out = String(settings.tronBikeStyle == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_TRONSHOWGRID")) { out = String(settings.tronShowGrid ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_TRONSHOWBORDER")) { out = String(settings.tronShowBorder ? "checked" : ""); return true; }
  if (!strcmp(n, "V_DINOSPEED")) { out = String(settings.dinoSpeed); return true; }
  if (!strcmp(n, "F_DINOSPEED")) { out = String(settings.dinoSpeed / 10.0, 1); return true; }
  if (!strcmp(n, "SEL_DINOCACTUSFREQ_0")) { out = String(settings.dinoCactusFreq == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DINOCACTUSFREQ_1")) { out = String(settings.dinoCactusFreq == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DINOCACTUSFREQ_2")) { out = String(settings.dinoCactusFreq == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_DINOSHOWCLOUDS")) { out = String(settings.dinoShowClouds ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_DINOSHOWDATE")) { out = String(settings.dinoShowDate ? "checked" : ""); return true; }
  if (!strcmp(n, "V_LIFESPEED")) { out = String(settings.lifeSpeed); return true; }
  if (!strcmp(n, "SEL_LIFEDENSITY_0")) { out = String(settings.lifeDensity == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_LIFEDENSITY_1")) { out = String(settings.lifeDensity == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_LIFEDENSITY_2")) { out = String(settings.lifeDensity == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "CHK_LIFESHOWDATE")) { out = String(settings.lifeShowDate ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_LIFESMALLCLOCK")) { out = String(settings.lifeSmallClock ? "checked" : ""); return true; }
  if (!strcmp(n, "CHK_LIFESMALLCELLS")) { out = String(settings.lifeSmallCells ? "checked" : ""); return true; }
  if (!strcmp(n, "SEL_LIFECLOCKPOS_0")) { out = String(settings.lifeClockPos == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_LIFECLOCKPOS_1")) { out = String(settings.lifeClockPos == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_LIFECLOCKPOS_2")) { out = String(settings.lifeClockPos == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_LIFESMALLCLOCK")) { out = String(settings.lifeSmallClock ? "block" : "none"); return true; }
  if (!strcmp(n, "SEL_USE24HOUR")) { out = String(settings.use24Hour ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_USE24HOUR_NOT")) { out = String(!settings.use24Hour ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DATEFORMAT_0")) { out = String(settings.dateFormat == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DATEFORMAT_1")) { out = String(settings.dateFormat == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DATEFORMAT_2")) { out = String(settings.dateFormat == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_DATEFORMAT_3")) { out = String(settings.dateFormat == 3 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_COLONBLINKMODE_0")) { out = String(settings.colonBlinkMode == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_COLONBLINKMODE_1")) { out = String(settings.colonBlinkMode == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_COLONBLINKMODE_2")) { out = String(settings.colonBlinkMode == 2 ? "selected" : ""); return true; }
  if (!strcmp(n, "V_COLONBLINKRATE")) { out = String(settings.colonBlinkRate); return true; }
  if (!strcmp(n, "F_COLONBLINKRATE")) { out = String(settings.colonBlinkRate / 10.0, 1); return true; }
  if (!strcmp(n, "SEL_REFRESHRATEMODE_0")) { out = String(settings.refreshRateMode == 0 ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_REFRESHRATEMODE_1")) { out = String(settings.refreshRateMode == 1 ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_REFRESHRATEMODE_1")) { out = String(settings.refreshRateMode == 1 ? "block" : "none"); return true; }
  if (!strcmp(n, "V_REFRESHRATEHZ")) { out = String(settings.refreshRateHz); return true; }
  if (!strcmp(n, "CHK_BOOSTANIMATIONREFRESH")) { out = String(settings.boostAnimationRefresh ? "checked" : ""); return true; }
  if (!strcmp(n, "V_DISPLAYBRIGHTNESS")) { out = String(settings.displayBrightness); return true; }
  if (!strcmp(n, "PCT_DISPLAYBRIGHTNESS")) { out = String((settings.displayBrightness * 100) / 255); return true; }
  if (!strcmp(n, "V_DIMBRIGHTNESS")) { out = String(settings.dimBrightness); return true; }
  if (!strcmp(n, "PCT_DIMBRIGHTNESS")) { out = String((settings.dimBrightness * 100) / 255); return true; }
  if (!strcmp(n, "V_DEVICENAME")) { out = String(settings.deviceName); return true; }
  if (!strcmp(n, "SEL_USESTATICIP_NOT")) { out = String(!settings.useStaticIP ? "selected" : ""); return true; }
  if (!strcmp(n, "SEL_USESTATICIP")) { out = String(settings.useStaticIP ? "selected" : ""); return true; }
  if (!strcmp(n, "DSP_USESTATICIP")) { out = String(settings.useStaticIP ? "block" : "none"); return true; }
  if (!strcmp(n, "V_STATICIP")) { out = String(settings.staticIP); return true; }
  if (!strcmp(n, "V_GATEWAY")) { out = String(settings.gateway); return true; }
  if (!strcmp(n, "V_SUBNET")) { out = String(settings.subnet); return true; }
  if (!strcmp(n, "V_DNS1")) { out = String(settings.dns1); return true; }
  if (!strcmp(n, "V_DNS2")) { out = String(settings.dns2); return true; }
  if (!strcmp(n, "V_NTPSERVER1")) { out = String(settings.ntpServer1); return true; }
  if (!strcmp(n, "V_NTPSERVER2")) { out = String(settings.ntpServer2); return true; }
  if (!strcmp(n, "CHK_SHOWIPATBOOT")) { out = String(settings.showIPAtBoot ? "checked" : ""); return true; }

  return false;
}

// ---- Guarded response streaming ----
// WiFiClient::write() blocks in 1s select retries when the peer stops reading
// (TCP zero window) and keeps the connection alive on EAGAIN, so a stalled
// browser used to hold loop() inside one handleClient() call until the 15s
// task watchdog rebooted the device mid page load. These helpers write to the
// socket non-blocking instead, wait for drain in short slices that keep the
// watchdog fed, and drop a client that stops draining. A healthy client is
// never cut off: the idle limit only trips when NO bytes move at all.
static const uint32_t STREAM_IDLE_LIMIT_MS = 4000;   // no bytes drained -> stalled
static const uint32_t STREAM_TOTAL_LIMIT_MS = 30000; // hard cap per response

static bool writeAllGuarded(int sock, const char* data, size_t len, uint32_t totalDeadline) {
  uint32_t idleDeadline = millis() + STREAM_IDLE_LIMIT_MS;
  while (len > 0) {
    uint32_t now = millis();
    if ((int32_t)(now - totalDeadline) >= 0 || (int32_t)(now - idleDeadline) >= 0) {
      return false; // client stalled
    }
    esp_task_wdt_reset();
    int sent = send(sock, data, len, MSG_DONTWAIT);
    if (sent > 0) {
      data += sent;
      len -= (size_t)sent;
      idleDeadline = millis() + STREAM_IDLE_LIMIT_MS;
      continue;
    }
    if (sent < 0 && errno != EAGAIN) return false; // client gone
    // Send buffer full - wait for the client to drain it (200ms slices so the
    // watchdog stays fed while we wait).
    fd_set wset;
    FD_ZERO(&wset);
    FD_SET(sock, &wset);
    struct timeval tv = {0, 200000};
    if (select(sock + 1, nullptr, &wset, nullptr, &tv) < 0) return false;
  }
  return true;
}

// sendContent() stand-in for the chunked template stream: same chunk framing,
// bounded blocking. The whole chunk (size line + payload + trailer) goes out
// as ONE send so the wire sees full segments - writing the tiny framing
// pieces separately triggered Nagle/delayed-ACK ping-pong that made page
// loads erratic. frame points at the buffer start; the payload must sit at
// frame+6 and leave two spare bytes after it (see streamTemplate's malloc).
static bool sendChunkGuarded(char* frame, size_t payloadLen, uint32_t totalDeadline) {
  if (payloadLen == 0) return true;
  WiFiClient client = server.client();
  int sock = client.fd();
  if (sock < 0 || !client.connected()) return false;
  char head[8];
  snprintf(head, sizeof(head), "%04x\r\n", (unsigned)payloadLen); // leading zeros are valid HEXDIG
  memcpy(frame, head, 6);
  frame[6 + payloadLen] = '\r';
  frame[6 + payloadLen + 1] = '\n';
  return writeAllGuarded(sock, frame, payloadLen + 8, totalDeadline);
}

// Stream PAGE_HTML from flash, resolving %TOKEN% placeholders on the fly.
// Literal HTML and resolved values flow through one fixed buffer that is
// flushed to the client only when full (HTTP chunked transfer).
static void streamTemplate(const char* tmpl, size_t tmplLen) {
  static const size_t BUF_SIZE = 4096;
  // Chunk frame layout: [6B size line][payload, up to BUF_SIZE][2B trailer].
  // sendChunkGuarded() fills the framing in place around the payload.
  char* buf = (char*)malloc(6 + BUF_SIZE + 2);
  if (!buf) {
    server.send(503, "text/plain", "Out of memory");
    return;
  }
  char* payload = buf + 6;
  size_t bufLen = 0;

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");
  const uint32_t deadline = millis() + STREAM_TOTAL_LIMIT_MS;
  bool clientOk = true;

  auto flush = [&]() {
    if (clientOk && bufLen > 0) clientOk = sendChunkGuarded(buf, bufLen, deadline);
    bufLen = 0;
  };

  auto emit = [&](const char* data, size_t len) {
    while (len > 0 && clientOk) {
      size_t space = BUF_SIZE - bufLen;
      size_t take = len < space ? len : space;
      memcpy(payload + bufLen, data, take);
      bufLen += take;
      data += take;
      len -= take;
      if (bufLen >= BUF_SIZE) flush();
    }
  };

  // On ESP32 PROGMEM is memory-mapped, so the template is readable directly.
  const char* end = tmpl + tmplLen;
  const char* pos = tmpl;
  const char* literalStart = tmpl;

  while (pos < end && clientOk) {
    if (*pos != '%') { pos++; continue; }
    if (pos + 1 >= end || !(pos[1] >= 'A' && pos[1] <= 'Z')) { pos++; continue; }

    const char* pEnd = pos + 1;
    while (pEnd < end && *pEnd != '%' && (pEnd - pos) < 40) pEnd++;
    if (pEnd >= end || *pEnd != '%') { pos++; continue; }

    bool valid = true;
    for (const char* c = pos + 1; c < pEnd; c++) {
      if (!((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_')) { valid = false; break; }
    }
    if (!valid) { pos++; continue; }

    size_t nameLen = pEnd - pos - 1;
    char name[40];
    if (nameLen >= sizeof(name)) { pos++; continue; }
    memcpy(name, pos + 1, nameLen);
    name[nameLen] = '\0';

    String value;
    if (resolvePlaceholder(name, value)) {
      if (pos > literalStart) emit(literalStart, pos - literalStart);
      if (value.length() > 0) emit(value.c_str(), value.length());
      pos = pEnd + 1;
      literalStart = pos;
    } else {
      pos++;
    }
  }

  if (clientOk) {
    if (end > literalStart) emit(literalStart, end - literalStart);
    flush();
  }
  if (clientOk) {
    server.sendContent(""); // terminating 0-length chunk
  } else {
    server.client().stop(); // stalled client - drop it, keep the clock alive
  }
  free(buf);
}

void handleRoot() {
  streamTemplate(PAGE_HTML, sizeof(PAGE_HTML) - 1);
}

// Stream a static PROGMEM asset (CSS/JS) in chunks. These contain no %TOKEN%s,
// so they are emitted verbatim and cached hard by the browser (fetched once).
static void streamStatic(const char* data, size_t len, const char* contentType) {
  server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
  server.setContentLength(len);
  server.send(200, contentType, "");
  // PROGMEM is memory-mapped on ESP32, so it can feed send() directly.
  WiFiClient client = server.client();
  int sock = client.fd();
  if (sock < 0 ||
      !writeAllGuarded(sock, data, len, millis() + STREAM_TOTAL_LIMIT_MS)) {
    client.stop(); // stalled client - drop it, keep the clock alive
  }
}

void handlePortalCss() {
  streamStatic(PORTAL_CSS, sizeof(PORTAL_CSS) - 1, "text/css");
}

void handlePortalJs() {
  streamStatic(PORTAL_JS, sizeof(PORTAL_JS) - 1, "application/javascript");
}

// Clamp every bounded setting into range. assertBounds() in utils only
// logs, which is enough for the web form (its inputs carry min/max) but
// not for an imported JSON file, which can carry anything. Shared by
// handleSave and handleImportConfig so the two cannot drift.
static void clampSetting(uint8_t& v, int lo, int hi, const char* name) {
  if (v < lo || v > hi) {
    Serial.printf("Import/save: %s out of range (%d), clamping to [%d,%d]%c",
                  name, v, lo, hi, '\n');
    v = v < lo ? lo : hi;
  }
}
static void clampSetting(int16_t& v, int lo, int hi, const char* name) {
  if (v < lo || v > hi) {
    Serial.printf("Import/save: %s out of range (%d), clamping to [%d,%d]%c",
                  name, v, lo, hi, '\n');
    v = v < lo ? lo : hi;
  }
}

void validateSettings() {
 if (!isValidClockStyle(settings.clockStyle)) {
 Serial.print("WARNING: unknown clockStyle, falling back to 0: ");
 Serial.println(settings.clockStyle);
 settings.clockStyle = 0;
 }
 clampSetting(settings.gmtOffset, -720, 840, "gmtOffset"); // -12h to +14h in minutes
 clampSetting(settings.colonBlinkMode, 0, 2, "colonBlinkMode");
 clampSetting(settings.colonBlinkRate, 5, 50, "colonBlinkRate");
 clampSetting(settings.refreshRateMode, 0, 1, "refreshRateMode");
 clampSetting(settings.refreshRateHz, 1, 60, "refreshRateHz");
 clampSetting(settings.marioBounceHeight, 10, 80, "marioBounceHeight");
 clampSetting(settings.marioBounceSpeed, 2, 15, "marioBounceSpeed");
 clampSetting(settings.marioWalkSpeed, 15, 35, "marioWalkSpeed");
 clampSetting(settings.pongBallSpeed, 16, 30, "pongBallSpeed");
 clampSetting(settings.pongBounceStrength, 1, 8, "pongBounceStrength");
 clampSetting(settings.pongBounceDamping, 50, 95, "pongBounceDamping");
 clampSetting(settings.pongPaddleWidth, 10, 40, "pongPaddleWidth");
 clampSetting(settings.pacmanSpeed, 5, 30, "pacmanSpeed");
 clampSetting(settings.pacmanEatingSpeed, 10, 50, "pacmanEatingSpeed");
 clampSetting(settings.pacmanMouthSpeed, 5, 20, "pacmanMouthSpeed");
 clampSetting(settings.pacmanPelletCount, 0, 20, "pacmanPelletCount");
 clampSetting(settings.spaceCharacterType, 0, 1, "spaceCharacterType");
 clampSetting(settings.spacePatrolSpeed, 2, 15, "spacePatrolSpeed");
 clampSetting(settings.spaceAttackSpeed, 10, 40, "spaceAttackSpeed");
 clampSetting(settings.spaceLaserSpeed, 20, 80, "spaceLaserSpeed");
 clampSetting(settings.spaceExplosionGravity, 3, 10, "spaceExplosionGravity");
 clampSetting(settings.snakeSpeed, 5, 30, "snakeSpeed");
 clampSetting(settings.snakeLength, 4, 12, "snakeLength");
 clampSetting(settings.tetrisFallSpeed, 5, 30, "tetrisFallSpeed");
 clampSetting(settings.tetrisBlockStyle, 0, 1, "tetrisBlockStyle");
 clampSetting(settings.tetrisAnimStyle, 0, 1, "tetrisAnimStyle");
 clampSetting(settings.tetrisDatePosition, 0, 1, "tetrisDatePosition");
 clampSetting(settings.tetrisDotSpeed, 5, 30, "tetrisDotSpeed");
 clampSetting(settings.tetrisDotOrder, 0, 1, "tetrisDotOrder");
 clampSetting(settings.asteroidsShipSpeed, 5, 25, "asteroidsShipSpeed");
 clampSetting(settings.asteroidsRockCount, 1, 4, "asteroidsRockCount");
 clampSetting(settings.asteroidsRockSpeed, 3, 20, "asteroidsRockSpeed");
 clampSetting(settings.tronBikeStyle, 0, 1, "tronBikeStyle");
 clampSetting(settings.dinoSpeed, 5, 30, "dinoSpeed");
 clampSetting(settings.dinoCactusFreq, 0, 2, "dinoCactusFreq");
 clampSetting(settings.lifeSpeed, 2, 20, "lifeSpeed");
 clampSetting(settings.lifeDensity, 0, 2, "lifeDensity");
 clampSetting(settings.lifeClockPos, 0, 2, "lifeClockPos");
 clampSetting(settings.weatherLayout, 0, 4, "weatherLayout");
}

void handleSave() {
 // Checked first so a typo is reported before anything has been changed
 HaConfig ha = settings.ha;
 if (server.hasArg("haUrl")) {
 // Copies, because the form only points at them
 String url = server.arg("haUrl"), token = server.arg("haToken"), temp = server.arg("haTempEntity"),
        hum = server.arg("haHumEntity"), printer = server.arg("haPrinterEntity"),
        media = server.arg("haMediaEntity"), lights = server.arg("haLightEntities");
 const char* err = haUpdateConfig(ha, {url.c_str(), token.c_str(), temp.c_str(), hum.c_str(),
                                       printer.c_str(), media.c_str(), lights.c_str()});
 if (err) {
 server.send(400, "application/json", String("{\"success\":false,\"message\":\"") + err + "\"}");
 return;
 }
 }
 MqttConfig mqtt = settings.mqtt;
 if (server.hasArg("mqttAddress")) {
 const char* err = mqttUpdateConfig(mqtt, server.arg("mqttAddress").c_str(), server.arg("mqttUser").c_str(),
                                    server.arg("mqttPassword").c_str());
 if (err) {
 server.send(400, "application/json", String("{\"success\":false,\"message\":\"") + err + "\"}");
 return;
 }
 }
 if (server.hasArg("cycleConfig")) {
 String cycle = server.arg("cycleConfig");
 CycleEntry checkedCycle[CYCLE_COUNT];
 if (cycle.length() >= sizeof(settings.cycleConfig) || !parseCycleConfig(cycle.c_str(), checkedCycle)) {
 server.send(400, "application/json", "{\"success\":false,\"message\":\"Invalid rotation: enable a clock and use 5-3600 seconds\"}");
 return;
 }
 strcpy(settings.cycleConfig, cycle.c_str());
 }
 if (server.hasArg("clockStyle")) {
 settings.clockStyle = server.arg("clockStyle").toInt();
 settings.readingStyles = 0;  // checkboxes on the same page
 for (int id = 0; id < 32; id++)
 if (server.hasArg("readings" + String(id))) settings.readingStyles |= 1UL << id;
 }

 // Handle new timezone region selector (value is now an index into timezone database)
 if (server.hasArg("timezoneRegion")) {
 String tzVal = server.arg("timezoneRegion");
 if (tzVal.length() > 0) {
 int idx = tzVal.toInt();
 size_t tzCount;
 const TimezoneRegion* regions = getSupportedTimezones(&tzCount);
 if (idx >= 0 && idx < (int)tzCount) {
 settings.timezoneIndex = (uint8_t)idx;
 strncpy(settings.timezoneString, regions[idx].posixString, 63);
 settings.timezoneString[63] = '\0';
 settings.gmtOffset = regions[idx].gmtOffsetMinutes;
 settings.daylightSaving = true;
 }
 }
 }

 // Legacy: handle old gmtOffset/dst fields if timezoneRegion is not set
 if (server.hasArg("gmtOffset") && strlen(settings.timezoneString) == 0) {
 settings.gmtOffset = server.arg("gmtOffset").toInt();
 }
 if (server.hasArg("dst") && strlen(settings.timezoneString) == 0) {
 settings.daylightSaving = server.arg("dst").toInt() == 1;
 }

 if (server.hasArg("use24Hour")) {
 settings.use24Hour = server.arg("use24Hour").toInt() == 1;
 }
 if (server.hasArg("dateFormat")) {
 settings.dateFormat = server.arg("dateFormat").toInt();
 }

 // Save clock position

 // Save clock offset

 // Save clock visibility checkbox

 // Save row mode selection

 // Save RPM format preference

 // Save network speed format preference

 // Save colon blink settings
 if (server.hasArg("colonBlinkMode")) {
 settings.colonBlinkMode = server.arg("colonBlinkMode").toInt();
 }
 if (server.hasArg("colonBlinkRate")) {
 settings.colonBlinkRate = server.arg("colonBlinkRate").toInt();
 }

 // Save refresh rate settings
 if (server.hasArg("refreshRateMode")) {
 settings.refreshRateMode = server.arg("refreshRateMode").toInt();
 }
 if (server.hasArg("refreshRateHz")) {
 settings.refreshRateHz = server.arg("refreshRateHz").toInt();
 }

 // Save animation boost checkbox
 settings.boostAnimationRefresh = server.hasArg("boostAnim");

 bool brightnessSettingsChanged = false;

 // Save display brightness
 if (server.hasArg("displayBrightness")) {
 uint8_t newBrightness = sanitizeBrightnessValue(server.arg("displayBrightness").toInt());
 if (newBrightness != settings.displayBrightness) {
 settings.displayBrightness = newBrightness;
 brightnessSettingsChanged = true;
 }
 }

#if TOUCH_BUTTON_ENABLED
 // Save touch button pin (rejects anything the hardware cannot drive)
 if (server.hasArg("touchButtonPin")) {
 int newTouchPin = server.arg("touchButtonPin").toInt();
 if (isValidTouchPin(newTouchPin) && newTouchPin != settings.touchButtonPin) {
 applyTouchButtonPin((uint8_t)newTouchPin); // rebinds the input immediately
 }
 }
#endif

#if LED_PWM_ENABLED
 // Save LED brightness
 if (server.hasArg("ledBrightness")) {
 settings.ledBrightness = server.arg("ledBrightness").toInt();
 settings.ledEnabled = settings.ledBrightness > 0; // slider drives on/off
 setLEDBrightness(settings.ledBrightness); // Apply immediately
 }
#endif

 // Night mode
 bool night = server.hasArg("nightEnabled");
 uint16_t nightStart = settings.nightStart, nightEnd = settings.nightEnd;
 haParseClock(server.arg("nightStart").c_str(), &nightStart);
 haParseClock(server.arg("nightEnd").c_str(), &nightEnd);
 if (night != settings.nightEnabled || nightStart != settings.nightStart || nightEnd != settings.nightEnd) {
 settings.nightEnabled = night;
 settings.nightStart = nightStart;
 settings.nightEnd = nightEnd;
 brightnessSettingsChanged = true;
 }
 if (server.hasArg("dimBrightness")) {
 uint8_t newDimBrightness = sanitizeBrightnessValue(server.arg("dimBrightness").toInt());
 if (newDimBrightness != settings.dimBrightness) {
 settings.dimBrightness = newDimBrightness;
 brightnessSettingsChanged = true;
 }
 }

 if (brightnessSettingsChanged) {
 refreshDisplayBrightnessNow();
 }

 // Save Mario bounce settings
 if (server.hasArg("marioBounceHeight")) {
 settings.marioBounceHeight = server.arg("marioBounceHeight").toInt();
 }
 if (server.hasArg("marioBounceSpeed")) {
 settings.marioBounceSpeed = server.arg("marioBounceSpeed").toInt();
 }
 // Save Mario smooth animation checkbox
 settings.marioSmoothAnimation = server.hasArg("marioSmoothAnimation");
 // Save Mario walk speed
 if (server.hasArg("marioWalkSpeed")) {
 settings.marioWalkSpeed = server.arg("marioWalkSpeed").toInt();
 }
 // Save Mario idle encounters
 settings.marioIdleEncounters = server.hasArg("marioIdleEncounters");
 if (server.hasArg("marioEncounterFreq")) {
 settings.marioEncounterFreq = constrain(server.arg("marioEncounterFreq").toInt(), 0, 3);
 }
 if (server.hasArg("marioEncounterSpeed")) {
 settings.marioEncounterSpeed = constrain(server.arg("marioEncounterSpeed").toInt(), 0, 2);
 }

 // Save Pong settings
 if (server.hasArg("pongBallSpeed")) {
 settings.pongBallSpeed = server.arg("pongBallSpeed").toInt();
 }
 if (server.hasArg("pongBounceStrength")) {
 settings.pongBounceStrength = server.arg("pongBounceStrength").toInt();
 }
 if (server.hasArg("pongBounceDamping")) {
 settings.pongBounceDamping = server.arg("pongBounceDamping").toInt();
 }
 if (server.hasArg("pongPaddleWidth")) {
 settings.pongPaddleWidth = server.arg("pongPaddleWidth").toInt();
 }
 settings.pongHorizontalBounce = server.hasArg("pongHorizontalBounce");

 // Save Pac-Man settings
 if (server.hasArg("pacmanSpeed")) {
 settings.pacmanSpeed = server.arg("pacmanSpeed").toInt();
 }
 if (server.hasArg("pacmanEatingSpeed")) {
 settings.pacmanEatingSpeed = server.arg("pacmanEatingSpeed").toInt();
 }
 if (server.hasArg("pacmanMouthSpeed")) {
 settings.pacmanMouthSpeed = server.arg("pacmanMouthSpeed").toInt();
 }
 if (server.hasArg("pacmanPelletCount")) {
 settings.pacmanPelletCount = server.arg("pacmanPelletCount").toInt();
 }
 settings.pacmanPelletRandomSpacing = server.hasArg("pacmanPelletRandomSpacing");
 settings.pacmanBounceEnabled = server.hasArg("pacmanBounceEnabled");

 // Save Space Clock settings
 if (server.hasArg("spaceCharacterType")) {
 settings.spaceCharacterType = server.arg("spaceCharacterType").toInt();
 }
 if (server.hasArg("spacePatrolSpeed")) {
 settings.spacePatrolSpeed = server.arg("spacePatrolSpeed").toInt();
 }
 if (server.hasArg("spaceAttackSpeed")) {
 settings.spaceAttackSpeed = server.arg("spaceAttackSpeed").toInt();
 }
 if (server.hasArg("spaceLaserSpeed")) {
 settings.spaceLaserSpeed = server.arg("spaceLaserSpeed").toInt();
 }
 if (server.hasArg("spaceExplosionGravity")) {
 settings.spaceExplosionGravity = server.arg("spaceExplosionGravity").toInt();
 }

 // Save Snake settings
 if (server.hasArg("snakeSpeed")) {
 settings.snakeSpeed = server.arg("snakeSpeed").toInt();
 }
 if (server.hasArg("snakeLength")) {
 settings.snakeLength = server.arg("snakeLength").toInt();
 }
 settings.snakeWallBorder = server.hasArg("snakeWallBorder");
 settings.snakeShowDate = server.hasArg("snakeShowDate");

 // Save Tetris settings
 if (server.hasArg("tetrisFallSpeed")) {
 settings.tetrisFallSpeed = server.arg("tetrisFallSpeed").toInt();
 }
 if (server.hasArg("tetrisBlockStyle")) {
 settings.tetrisBlockStyle = server.arg("tetrisBlockStyle").toInt();
 }
 settings.tetrisIdleTumble = server.hasArg("tetrisIdleTumble");
 settings.tetrisDigitBounce = server.hasArg("tetrisDigitBounce");
 settings.tetrisSmoothGame = server.hasArg("tetrisSmoothGame");
 if (server.hasArg("tetrisAnimStyle")) {
 settings.tetrisAnimStyle = server.arg("tetrisAnimStyle").toInt();
 }
 settings.tetrisShowDate = server.hasArg("tetrisShowDate");
 if (server.hasArg("tetrisDatePosition")) {
 settings.tetrisDatePosition = server.arg("tetrisDatePosition").toInt();
 }
 if (server.hasArg("tetrisDotSpeed")) {
 settings.tetrisDotSpeed = server.arg("tetrisDotSpeed").toInt();
 }
 if (server.hasArg("tetrisDotOrder")) {
 settings.tetrisDotOrder = server.arg("tetrisDotOrder").toInt();
 }

 // Save Asteroids settings
 if (server.hasArg("asteroidsShipSpeed")) {
 settings.asteroidsShipSpeed = server.arg("asteroidsShipSpeed").toInt();
 }
 if (server.hasArg("asteroidsRockCount")) {
 settings.asteroidsRockCount = server.arg("asteroidsRockCount").toInt();
 }
 if (server.hasArg("asteroidsRockSpeed")) {
 settings.asteroidsRockSpeed = server.arg("asteroidsRockSpeed").toInt();
 }
 settings.asteroidsShowDate = server.hasArg("asteroidsShowDate");
 settings.asteroidsTransparent = server.hasArg("asteroidsTransparent");

 // Save Dino Runner settings
 if (server.hasArg("tronBikeStyle")) {
 settings.tronBikeStyle = server.arg("tronBikeStyle").toInt();
 }
 settings.tronShowGrid = server.hasArg("tronShowGrid");
 settings.tronShowBorder = server.hasArg("tronShowBorder");
 // Checkboxes only appear in the POST body when ticked, so their absence is
 // the "off" signal - same pattern as every other checkbox on this form.
 if (server.hasArg("dinoSpeed")) {
 settings.dinoSpeed = server.arg("dinoSpeed").toInt();
 }
 if (server.hasArg("dinoCactusFreq")) {
 settings.dinoCactusFreq = server.arg("dinoCactusFreq").toInt();
 }
 settings.dinoShowClouds = server.hasArg("dinoShowClouds");
 settings.dinoShowDate = server.hasArg("dinoShowDate");
 if (server.hasArg("lifeSpeed")) {
 settings.lifeSpeed = server.arg("lifeSpeed").toInt();
 }
 if (server.hasArg("lifeDensity")) {
 settings.lifeDensity = server.arg("lifeDensity").toInt();
 }
 settings.lifeShowDate = server.hasArg("lifeShowDate");
 settings.lifeSmallClock = server.hasArg("lifeSmallClock");
 settings.lifeSmallCells = server.hasArg("lifeSmallCells");
 settings.dragonIdleTricks = server.hasArg("dragonIdleTricks");
 if (server.hasArg("weatherLat") && server.hasArg("weatherLon")) {
 // Empty fields clear the location (0,0 is the "unset" marker)
 float lat = server.arg("weatherLat").toFloat();
 float lon = server.arg("weatherLon").toFloat();
 if (lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180) {
 settings.weatherLat = lat;
 settings.weatherLon = lon;
 }
 settings.weatherUseFahrenheit = server.hasArg("weatherFahrenheit");
 if (server.hasArg("weatherLayout")) settings.weatherLayout = server.arg("weatherLayout").toInt();
 weatherSettingsChanged();
 }
 if (memcmp(&ha, &settings.ha, sizeof(ha))) {
 settings.ha = ha;
 haSettingsChanged();
 }
 if (memcmp(&mqtt, &settings.mqtt, sizeof(mqtt))) {
 settings.mqtt = mqtt;
 mqttSettingsChanged();
 }
 mqttAnnounce();  // the device name or the screens on offer may be different
 if (server.hasArg("haUrl")) {  // the checkboxes below are on the same page
 settings.updateAuto = server.hasArg("updateAuto");
 settings.printerAuto = server.hasArg("printerAuto");
 settings.mediaAuto = server.hasArg("mediaAuto");
 settings.buttonStyles = server.arg("buttonStyles") == "1";
 settings.screenHold = constrain(server.arg("screenHold").toInt(), 5L, 3600L);
 }
 if (server.hasArg("lifeClockPos")) {
 settings.lifeClockPos = server.arg("lifeClockPos").toInt();
 }

 // Save network configuration
 if (server.hasArg("deviceName")) {
   String name = server.arg("deviceName");
   name.trim();
   if (name.length() > 0 && name.length() <= 31) {
     // Sanitize: only allow letters, numbers, hyphens
     bool valid = true;
     for (unsigned int i = 0; i < name.length(); i++) {
       char c = name.charAt(i);
       if (!isalnum(c) && c != '-') { valid = false; break; }
     }
     if (valid && isalpha(name.charAt(0))) {
       bool nameChanged = (strcmp(settings.deviceName, name.c_str()) != 0);
       safeCopyString(settings.deviceName, name.c_str(), sizeof(settings.deviceName));
       if (nameChanged) {
         initMDNS();  // Re-register mDNS with new name
       }
     }
   }
 }
 settings.showIPAtBoot = server.hasArg("showIPAtBoot");
 bool previousStaticIPSetting = settings.useStaticIP;
 if (server.hasArg("useStaticIP")) {
 settings.useStaticIP = server.arg("useStaticIP").toInt() == 1;
 }
 if (server.hasArg("staticIP")) {
 String ipStr = server.arg("staticIP");
 if (ipStr.length() > 0 && validateIP(ipStr.c_str())) {
 safeCopyString(settings.staticIP, ipStr.c_str(), sizeof(settings.staticIP));
 } else if (ipStr.length() > 0) {
 Serial.println("WARNING: Invalid static IP format, ignoring");
 }
 }
 if (server.hasArg("gateway")) {
 String ipStr = server.arg("gateway");
 if (ipStr.length() > 0 && validateIP(ipStr.c_str())) {
 safeCopyString(settings.gateway, ipStr.c_str(), sizeof(settings.gateway));
 } else if (ipStr.length() > 0) {
 Serial.println("WARNING: Invalid gateway format, ignoring");
 }
 }
 if (server.hasArg("subnet")) {
 String ipStr = server.arg("subnet");
 if (ipStr.length() > 0 && validateIP(ipStr.c_str())) {
 safeCopyString(settings.subnet, ipStr.c_str(), sizeof(settings.subnet));
 } else if (ipStr.length() > 0) {
 Serial.println("WARNING: Invalid subnet format, ignoring");
 }
 }
 if (server.hasArg("dns1")) {
 String ipStr = server.arg("dns1");
 if (ipStr.length() > 0 && validateIP(ipStr.c_str())) {
 safeCopyString(settings.dns1, ipStr.c_str(), sizeof(settings.dns1));
 } else if (ipStr.length() > 0) {
 Serial.println("WARNING: Invalid DNS1 format, ignoring");
 }
 }
 if (server.hasArg("dns2")) {
 String ipStr = server.arg("dns2");
 if (ipStr.length() > 0 && validateIP(ipStr.c_str())) {
 safeCopyString(settings.dns2, ipStr.c_str(), sizeof(settings.dns2));
 } else if (ipStr.length() > 0) {
 Serial.println("WARNING: Invalid DNS2 format, ignoring");
 }
 }
 // NTP servers accept hostname or IP; empty = fall back to compiled default.
 if (server.hasArg("ntpServer1")) {
 String s = server.arg("ntpServer1");
 s.trim();
 safeCopyString(settings.ntpServer1, s.c_str(), sizeof(settings.ntpServer1));
 }
 if (server.hasArg("ntpServer2")) {
 String s = server.arg("ntpServer2");
 s.trim();
 safeCopyString(settings.ntpServer2, s.c_str(), sizeof(settings.ntpServer2));
 }

 validateSettings();

 saveSettings();
 applyTimezone();
 ntpSynced = false; // Force NTP resync after timezone change

 // Reset every clock's animation state (one source of truth in
 // clock_globals.cpp; also clears time_overridden and Pac-Man eat-queue
 // residue).
 resetClockAnimationState();

 // Check if network settings changed - if so, restart is required
 bool networkChanged = (previousStaticIPSetting != settings.useStaticIP);

 // Return JSON response for AJAX
 String json = "{\"success\":true,\"networkChanged\":" + String(networkChanged ? "true" : "false") + "}";
 server.send(200, "application/json", json);

 // If network settings changed, restart after a delay
 if (networkChanged) {
 delay(1000); // Give time for response to be sent
 Serial.println("Network settings changed, restarting...");
 updateConfirm();
 ESP.restart();
 }
}

void handleReset() {
 String html = R"rawliteral(
<!DOCTYPE html><html><head><title>Factory Reset</title><style> body{font-family:Arial;background:#1a1a2e;color:#e94560;display:flex;justify-content:center;align-items:center;height:100vh;margin:0}.msg{text-align:center}</style></head><body><div class="msg"><h1>&#128260;</h1><p>Factory reset in progress...<br>All settings erased.<br>Connect to "PCMonitor-Setup" to reconfigure.</p></div></body></html>
)rawliteral";

 // Send HTML (small page)
 server.send(200, "text/html", html);
 delay(1000);

 // Erase all application settings from NVS
 preferences.begin("pcmonitor", false);
 preferences.clear();
 preferences.end();

 // Erase WiFi credentials
 wifiManager.resetSettings();

 updateConfirm();
 ESP.restart();
}

// Export configuration as JSON
void handleExportConfig() {
 String json = "{";

 // Clock settings
 json += "\"clockStyle\":" + String(settings.clockStyle) + ",";
 json += "\"cycleConfig\":\"" + String(settings.cycleConfig) + "\",";
 json += "\"timezoneString\":\"" + String(settings.timezoneString) + "\",";
 json += "\"gmtOffset\":" + String(settings.gmtOffset) + ",";
 json += "\"daylightSaving\":" + String(settings.daylightSaving ? "true" : "false") + ",";
 json += "\"use24Hour\":" + String(settings.use24Hour ? "true" : "false") + ",";
 json += "\"dateFormat\":" + String(settings.dateFormat) + ",";
 json += "\"deviceName\":\"" + String(settings.deviceName) + "\",";
 json += "\"showIPAtBoot\":" + String(settings.showIPAtBoot ? "true" : "false") + ",";
 json += "\"ntpServer1\":\"" + String(settings.ntpServer1) + "\",";
 json += "\"ntpServer2\":\"" + String(settings.ntpServer2) + "\",";

 // Display, animation and visualizer settings. Without these an exported
 // config restores the layout but not how anything actually looks.
 json += "\"colonBlinkMode\":" + String(settings.colonBlinkMode) + ",";
 json += "\"colonBlinkRate\":" + String(settings.colonBlinkRate) + ",";
 json += "\"refreshRateMode\":" + String(settings.refreshRateMode) + ",";
 json += "\"refreshRateHz\":" + String(settings.refreshRateHz) + ",";
 json += "\"displayBrightness\":" + String(settings.displayBrightness) + ",";
#if TOUCH_BUTTON_ENABLED
 json += "\"touchButtonPin\":" + String(settings.touchButtonPin) + ",";
#endif
 json += "\"dimBrightness\":" + String(settings.dimBrightness) + ",";
 json += "\"marioBounceHeight\":" + String(settings.marioBounceHeight) + ",";
 json += "\"marioBounceSpeed\":" + String(settings.marioBounceSpeed) + ",";
 json += "\"marioWalkSpeed\":" + String(settings.marioWalkSpeed) + ",";
 json += "\"marioEncounterFreq\":" + String(settings.marioEncounterFreq) + ",";
 json += "\"marioEncounterSpeed\":" + String(settings.marioEncounterSpeed) + ",";
 json += "\"spaceCharacterType\":" + String(settings.spaceCharacterType) + ",";
 json += "\"spacePatrolSpeed\":" + String(settings.spacePatrolSpeed) + ",";
 json += "\"spaceAttackSpeed\":" + String(settings.spaceAttackSpeed) + ",";
 json += "\"spaceLaserSpeed\":" + String(settings.spaceLaserSpeed) + ",";
 json += "\"spaceExplosionGravity\":" + String(settings.spaceExplosionGravity) + ",";
 json += "\"pongBallSpeed\":" + String(settings.pongBallSpeed) + ",";
 json += "\"pongBounceStrength\":" + String(settings.pongBounceStrength) + ",";
 json += "\"pongBounceDamping\":" + String(settings.pongBounceDamping) + ",";
 json += "\"pongPaddleWidth\":" + String(settings.pongPaddleWidth) + ",";
 json += "\"pacmanSpeed\":" + String(settings.pacmanSpeed) + ",";
 json += "\"pacmanEatingSpeed\":" + String(settings.pacmanEatingSpeed) + ",";
 json += "\"pacmanMouthSpeed\":" + String(settings.pacmanMouthSpeed) + ",";
 json += "\"pacmanPelletCount\":" + String(settings.pacmanPelletCount) + ",";
 json += "\"snakeSpeed\":" + String(settings.snakeSpeed) + ",";
 json += "\"snakeLength\":" + String(settings.snakeLength) + ",";
 json += "\"tetrisFallSpeed\":" + String(settings.tetrisFallSpeed) + ",";
 json += "\"tetrisBlockStyle\":" + String(settings.tetrisBlockStyle) + ",";
 json += "\"tetrisAnimStyle\":" + String(settings.tetrisAnimStyle) + ",";
 json += "\"tetrisDatePosition\":" + String(settings.tetrisDatePosition) + ",";
 json += "\"tetrisDotSpeed\":" + String(settings.tetrisDotSpeed) + ",";
 json += "\"tetrisDotOrder\":" + String(settings.tetrisDotOrder) + ",";
 json += "\"asteroidsShipSpeed\":" + String(settings.asteroidsShipSpeed) + ",";
 json += "\"asteroidsRockCount\":" + String(settings.asteroidsRockCount) + ",";
 json += "\"asteroidsRockSpeed\":" + String(settings.asteroidsRockSpeed) + ",";
 json += "\"dinoSpeed\":" + String(settings.dinoSpeed) + ",";
 json += "\"dinoCactusFreq\":" + String(settings.dinoCactusFreq) + ",";
 json += "\"lifeSpeed\":" + String(settings.lifeSpeed) + ",";
 json += "\"lifeDensity\":" + String(settings.lifeDensity) + ",";
 json += "\"lifeClockPos\":" + String(settings.lifeClockPos) + ",";
 json += "\"tronBikeStyle\":" + String(settings.tronBikeStyle) + ",";
 json += "\"boostAnimationRefresh\":" + String(settings.boostAnimationRefresh ? "true" : "false") + ",";
 json += "\"marioSmoothAnimation\":" + String(settings.marioSmoothAnimation ? "true" : "false") + ",";
 json += "\"marioIdleEncounters\":" + String(settings.marioIdleEncounters ? "true" : "false") + ",";
 json += "\"pongHorizontalBounce\":" + String(settings.pongHorizontalBounce ? "true" : "false") + ",";
 json += "\"pacmanPelletRandomSpacing\":" + String(settings.pacmanPelletRandomSpacing ? "true" : "false") + ",";
 json += "\"pacmanBounceEnabled\":" + String(settings.pacmanBounceEnabled ? "true" : "false") + ",";
 json += "\"snakeWallBorder\":" + String(settings.snakeWallBorder ? "true" : "false") + ",";
 json += "\"snakeShowDate\":" + String(settings.snakeShowDate ? "true" : "false") + ",";
 json += "\"tetrisIdleTumble\":" + String(settings.tetrisIdleTumble ? "true" : "false") + ",";
 json += "\"tetrisShowDate\":" + String(settings.tetrisShowDate ? "true" : "false") + ",";
 json += "\"tetrisDigitBounce\":" + String(settings.tetrisDigitBounce ? "true" : "false") + ",";
 json += "\"tetrisSmoothGame\":" + String(settings.tetrisSmoothGame ? "true" : "false") + ",";
 json += "\"asteroidsShowDate\":" + String(settings.asteroidsShowDate ? "true" : "false") + ",";
 json += "\"asteroidsTransparent\":" + String(settings.asteroidsTransparent ? "true" : "false") + ",";
 json += "\"dinoShowClouds\":" + String(settings.dinoShowClouds ? "true" : "false") + ",";
 json += "\"dinoShowDate\":" + String(settings.dinoShowDate ? "true" : "false") + ",";
 json += "\"lifeShowDate\":" + String(settings.lifeShowDate ? "true" : "false") + ",";
 json += "\"lifeSmallClock\":" + String(settings.lifeSmallClock ? "true" : "false") + ",";
 json += "\"lifeSmallCells\":" + String(settings.lifeSmallCells ? "true" : "false") + ",";
 json += "\"dragonIdleTricks\":" + String(settings.dragonIdleTricks ? "true" : "false") + ",";
 json += "\"weatherLat\":" + String(settings.weatherLat, 4) + ",";
 json += "\"weatherLon\":" + String(settings.weatherLon, 4) + ",";
 json += "\"weatherUseFahrenheit\":" + String(settings.weatherUseFahrenheit ? "true" : "false") + ",";
 json += "\"weatherLayout\":" + String(settings.weatherLayout) + ",";
 // The access token is left out on purpose: this endpoint is open to anyone on
 // the network and the file gets passed around.
 json += "\"haUrl\":\"" + haAddress() + "\",";
 json += "\"haTempEntity\":\"" + String(settings.ha.tempEntity) + "\",";
 json += "\"haHumEntity\":\"" + String(settings.ha.humEntity) + "\",";
 json += "\"haPrinterEntity\":\"" + String(settings.ha.printerEntity) + "\",";
 json += "\"haMediaEntity\":\"" + String(settings.ha.mediaEntity) + "\",";
 json += "\"haLightEntities\":\"" + String(settings.ha.lightEntities) + "\",";
 json += "\"mqttAddress\":\"" + mqttAddress() + "\",";  // without the password, like the token
 json += "\"mqttUser\":\"" + String(settings.mqtt.user) + "\",";
 json += "\"updateAuto\":" + String(settings.updateAuto ? "true" : "false") + ",";
 json += "\"readingStyles\":" + String(settings.readingStyles) + ",";
 json += "\"printerAuto\":" + String(settings.printerAuto ? "true" : "false") + ",";
 json += "\"mediaAuto\":" + String(settings.mediaAuto ? "true" : "false") + ",";
 json += "\"buttonStyles\":" + String(settings.buttonStyles ? "true" : "false") + ",";
 json += "\"screenHold\":" + String(settings.screenHold) + ",";
 json += "\"nightEnabled\":" + String(settings.nightEnabled ? "true" : "false") + ",";
 json += "\"nightStart\":\"" + clockValue(settings.nightStart) + "\",";
 json += "\"nightEnd\":\"" + clockValue(settings.nightEnd) + "\",";
 json += "\"tronShowGrid\":" + String(settings.tronShowGrid ? "true" : "false") + ",";
 json += "\"tronShowBorder\":" + String(settings.tronShowBorder ? "true" : "false");

 json += "}";

 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.setContentLength(json.length());
 server.send(200, "application/json", "");
 WiFiClient client = server.client();
 int sock = client.fd();
 if (sock < 0 ||
     !writeAllGuarded(sock, json.c_str(), json.length(), millis() + STREAM_TOTAL_LIMIT_MS)) {
  client.stop();
 }
}

// Import configuration from JSON
// Probe an NTP server without disturbing the running clock: send a raw SNTP
// request from a throwaway UDP socket and report whether it answers. Used by the
// "Test" button next to the NTP server fields in the web UI.
void handleNtpTest() {
 String srv = server.arg("server");
 srv.trim();
 if (srv.length() == 0) srv = NTP_SERVER_PRIMARY;

 IPAddress ip;
 if (!WiFi.hostByName(srv.c_str(), ip)) {
 server.send(200, "application/json", "{\"success\":false,\"error\":\"resolve\"}");
 return;
 }

 WiFiUDP ntpUdp;
 if (!ntpUdp.begin(2390)) {  // ephemeral local port, distinct from stats (4210)
 server.send(200, "application/json", "{\"success\":false,\"error\":\"socket\"}");
 return;
 }

 uint8_t pkt[48];
 memset(pkt, 0, sizeof(pkt));
 pkt[0] = 0x1B;  // LI=0, VN=3, Mode=3 (client)
 ntpUdp.beginPacket(ip, 123);
 ntpUdp.write(pkt, sizeof(pkt));
 ntpUdp.endPacket();

 bool got = false;
 unsigned long start = millis();
 while (millis() - start < 3000) {  // generous: public pool members can be slow
 if (ntpUdp.parsePacket() >= 48) { got = true; break; }
 delay(10);
 }

 if (!got) {
 ntpUdp.stop();
 server.send(200, "application/json", "{\"success\":false,\"error\":\"timeout\"}");
 return;
 }

 ntpUdp.read(pkt, sizeof(pkt));
 ntpUdp.stop();

 // Transmit timestamp seconds (bytes 40..43), NTP epoch 1900 -> Unix epoch 1970.
 uint32_t secs1900 = ((uint32_t)pkt[40] << 24) | ((uint32_t)pkt[41] << 16) |
                     ((uint32_t)pkt[42] << 8) | (uint32_t)pkt[43];
 if (secs1900 < 2208988800UL) {  // before 1970 => bogus reply
 server.send(200, "application/json", "{\"success\":false,\"error\":\"badreply\"}");
 return;
 }
 time_t t = (time_t)(secs1900 - 2208988800UL);
 struct tm g;
 gmtime_r(&t, &g);
 char buf[16];
 snprintf(buf, sizeof(buf), "%02d:%02d:%02d", g.tm_hour, g.tm_min, g.tm_sec);
 server.send(200, "application/json",
             String("{\"success\":true,\"time\":\"") + buf + "\"}");
}

void handleImportConfig() {
 if (server.hasArg("plain")) {
 String body = server.arg("plain");

 JsonDocument doc;
 DeserializationError error = deserializeJson(doc, body);

 if (error) {
 server.send(400, "application/json", "{\"success\":false,\"message\":\"Invalid JSON\"}");
 return;
 }

 // An exported file has no token: the saved one stays when the address is the
 // same, and is dropped when the file points somewhere else.
 HaConfig ha = settings.ha;
 if (doc["haUrl"].is<const char*>()) {
 const char* url = doc["haUrl"];
 char host[sizeof(ha.host)];
 uint16_t port;
 const char* err = haParseAddress(url, host, sizeof(host), &port);
 if (!err) {
 if (strcmp(host, ha.host) || port != ha.port) ha.token[0] = '\0';
 err = haUpdateConfig(ha, {url, doc["haToken"], doc["haTempEntity"], doc["haHumEntity"],
                           doc["haPrinterEntity"], doc["haMediaEntity"], doc["haLightEntities"]});
 }
 if (err) {
 server.send(400, "application/json", String("{\"success\":false,\"message\":\"") + err + "\"}");
 return;
 }
 }

 MqttConfig mqtt = settings.mqtt;
 if (doc["mqttAddress"].is<const char*>()) {
 char host[sizeof(mqtt.host)];
 uint16_t port;
 const char* err = mqttParseAddress(doc["mqttAddress"], host, sizeof(host), &port);
 if (!err) {
 if (strcmp(host, mqtt.host) || port != mqtt.port) mqtt.password[0] = '\0';
 err = mqttUpdateConfig(mqtt, doc["mqttAddress"], doc["mqttUser"], doc["mqttPassword"]);
 }
 if (err) {
 server.send(400, "application/json", String("{\"success\":false,\"message\":\"") + err + "\"}");
 return;
 }
 }

 // Import clock settings
 if (!doc["cycleConfig"].isNull()) {
 char cycle[sizeof(settings.cycleConfig)] = "";
 const char* given = doc["cycleConfig"];
 if (given && strlen(given) < sizeof(cycle)) strcpy(cycle, given);
 dropHomeScreens(cycle);
 CycleEntry checkedCycle[CYCLE_COUNT];
 if (!parseCycleConfig(cycle, checkedCycle)) {
 server.send(400, "application/json", "{\"success\":false,\"message\":\"Invalid rotation\"}");
 return;
 }
 strcpy(settings.cycleConfig, cycle);
 }
 if (!doc["clockStyle"].isNull()) settings.clockStyle = doc["clockStyle"];
 if (doc["idleScreen"].is<int>()) setStyleFromIdleScreen(doc["idleScreen"], doc["idleSeconds"] | 30);  // before 2.4.0
 if (doc["readingStyles"].is<uint32_t>()) settings.readingStyles = doc["readingStyles"];
 if (!doc["timezoneString"].isNull()) {
 const char* tz = doc["timezoneString"];
 if (tz && strlen(tz) < 64) {
 strncpy(settings.timezoneString, tz, 63);
 settings.timezoneString[63] = '\0';
 // Imported string has no database index. Mark as custom (255) so the
 // boot-time auto-heal in settings.cpp does not overwrite it from a
 // stale timezoneIndex left over from a previous dropdown selection.
 settings.timezoneIndex = 255;
 }
 }
 // Legacy: import old gmtOffset/dst if timezoneString is not provided
 if (!doc["gmtOffset"].isNull()) settings.gmtOffset = doc["gmtOffset"];
 if (!doc["daylightSaving"].isNull()) settings.daylightSaving = doc["daylightSaving"];
 if (!doc["use24Hour"].isNull()) settings.use24Hour = doc["use24Hour"];
 if (!doc["dateFormat"].isNull()) settings.dateFormat = doc["dateFormat"];
 if (!doc["showIPAtBoot"].isNull()) settings.showIPAtBoot = doc["showIPAtBoot"];
 if (!doc["deviceName"].isNull()) {
   const char* name = doc["deviceName"];
   if (name && strlen(name) > 0 && strlen(name) <= 31) {
     strncpy(settings.deviceName, name, 31);
     settings.deviceName[31] = '\0';
   }
 }
 if (!doc["ntpServer1"].isNull()) {
   const char* s = doc["ntpServer1"];
   if (s) { strncpy(settings.ntpServer1, s, 63); settings.ntpServer1[63] = '\0'; }
 }
 if (!doc["ntpServer2"].isNull()) {
   const char* s = doc["ntpServer2"];
   if (s) { strncpy(settings.ntpServer2, s, 63); settings.ntpServer2[63] = '\0'; }
 }

 // Display, animation and visualizer settings (see handleExportConfig).
 if (!doc["colonBlinkMode"].isNull()) settings.colonBlinkMode = doc["colonBlinkMode"];
 if (!doc["colonBlinkRate"].isNull()) settings.colonBlinkRate = doc["colonBlinkRate"];
 if (!doc["refreshRateMode"].isNull()) settings.refreshRateMode = doc["refreshRateMode"];
 if (!doc["refreshRateHz"].isNull()) settings.refreshRateHz = doc["refreshRateHz"];
 if (!doc["displayBrightness"].isNull()) settings.displayBrightness = doc["displayBrightness"];
#if TOUCH_BUTTON_ENABLED
 if (!doc["touchButtonPin"].isNull()) {
 int importedTouchPin = doc["touchButtonPin"];
 if (isValidTouchPin(importedTouchPin)) applyTouchButtonPin((uint8_t)importedTouchPin);
 }
#endif
 if (!doc["dimBrightness"].isNull()) settings.dimBrightness = doc["dimBrightness"];
 if (!doc["marioBounceHeight"].isNull()) settings.marioBounceHeight = doc["marioBounceHeight"];
 if (!doc["marioBounceSpeed"].isNull()) settings.marioBounceSpeed = doc["marioBounceSpeed"];
 if (!doc["marioWalkSpeed"].isNull()) settings.marioWalkSpeed = doc["marioWalkSpeed"];
 if (!doc["marioEncounterFreq"].isNull()) settings.marioEncounterFreq = doc["marioEncounterFreq"];
 if (!doc["marioEncounterSpeed"].isNull()) settings.marioEncounterSpeed = doc["marioEncounterSpeed"];
 if (!doc["spaceCharacterType"].isNull()) settings.spaceCharacterType = doc["spaceCharacterType"];
 if (!doc["spacePatrolSpeed"].isNull()) settings.spacePatrolSpeed = doc["spacePatrolSpeed"];
 if (!doc["spaceAttackSpeed"].isNull()) settings.spaceAttackSpeed = doc["spaceAttackSpeed"];
 if (!doc["spaceLaserSpeed"].isNull()) settings.spaceLaserSpeed = doc["spaceLaserSpeed"];
 if (!doc["spaceExplosionGravity"].isNull()) settings.spaceExplosionGravity = doc["spaceExplosionGravity"];
 if (!doc["pongBallSpeed"].isNull()) settings.pongBallSpeed = doc["pongBallSpeed"];
 if (!doc["pongBounceStrength"].isNull()) settings.pongBounceStrength = doc["pongBounceStrength"];
 if (!doc["pongBounceDamping"].isNull()) settings.pongBounceDamping = doc["pongBounceDamping"];
 if (!doc["pongPaddleWidth"].isNull()) settings.pongPaddleWidth = doc["pongPaddleWidth"];
 if (!doc["pacmanSpeed"].isNull()) settings.pacmanSpeed = doc["pacmanSpeed"];
 if (!doc["pacmanEatingSpeed"].isNull()) settings.pacmanEatingSpeed = doc["pacmanEatingSpeed"];
 if (!doc["pacmanMouthSpeed"].isNull()) settings.pacmanMouthSpeed = doc["pacmanMouthSpeed"];
 if (!doc["pacmanPelletCount"].isNull()) settings.pacmanPelletCount = doc["pacmanPelletCount"];
 if (!doc["snakeSpeed"].isNull()) settings.snakeSpeed = doc["snakeSpeed"];
 if (!doc["snakeLength"].isNull()) settings.snakeLength = doc["snakeLength"];
 if (!doc["tetrisFallSpeed"].isNull()) settings.tetrisFallSpeed = doc["tetrisFallSpeed"];
 if (!doc["tetrisBlockStyle"].isNull()) settings.tetrisBlockStyle = doc["tetrisBlockStyle"];
 if (!doc["tetrisAnimStyle"].isNull()) settings.tetrisAnimStyle = doc["tetrisAnimStyle"];
 if (!doc["tetrisDatePosition"].isNull()) settings.tetrisDatePosition = doc["tetrisDatePosition"];
 if (!doc["tetrisDotSpeed"].isNull()) settings.tetrisDotSpeed = doc["tetrisDotSpeed"];
 if (!doc["tetrisDotOrder"].isNull()) settings.tetrisDotOrder = doc["tetrisDotOrder"];
 if (!doc["asteroidsShipSpeed"].isNull()) settings.asteroidsShipSpeed = doc["asteroidsShipSpeed"];
 if (!doc["asteroidsRockCount"].isNull()) settings.asteroidsRockCount = doc["asteroidsRockCount"];
 if (!doc["asteroidsRockSpeed"].isNull()) settings.asteroidsRockSpeed = doc["asteroidsRockSpeed"];
 if (!doc["dinoSpeed"].isNull()) settings.dinoSpeed = doc["dinoSpeed"];
 if (!doc["dinoCactusFreq"].isNull()) settings.dinoCactusFreq = doc["dinoCactusFreq"];
 if (!doc["lifeSpeed"].isNull()) settings.lifeSpeed = doc["lifeSpeed"];
 if (!doc["lifeDensity"].isNull()) settings.lifeDensity = doc["lifeDensity"];
 if (!doc["lifeClockPos"].isNull()) settings.lifeClockPos = doc["lifeClockPos"];
 if (!doc["tronBikeStyle"].isNull()) settings.tronBikeStyle = doc["tronBikeStyle"];
 if (!doc["boostAnimationRefresh"].isNull()) settings.boostAnimationRefresh = doc["boostAnimationRefresh"];
 if (!doc["marioSmoothAnimation"].isNull()) settings.marioSmoothAnimation = doc["marioSmoothAnimation"];
 if (!doc["marioIdleEncounters"].isNull()) settings.marioIdleEncounters = doc["marioIdleEncounters"];
 if (!doc["pongHorizontalBounce"].isNull()) settings.pongHorizontalBounce = doc["pongHorizontalBounce"];
 if (!doc["pacmanPelletRandomSpacing"].isNull()) settings.pacmanPelletRandomSpacing = doc["pacmanPelletRandomSpacing"];
 if (!doc["pacmanBounceEnabled"].isNull()) settings.pacmanBounceEnabled = doc["pacmanBounceEnabled"];
 if (!doc["snakeWallBorder"].isNull()) settings.snakeWallBorder = doc["snakeWallBorder"];
 if (!doc["snakeShowDate"].isNull()) settings.snakeShowDate = doc["snakeShowDate"];
 if (!doc["tetrisIdleTumble"].isNull()) settings.tetrisIdleTumble = doc["tetrisIdleTumble"];
 if (!doc["tetrisShowDate"].isNull()) settings.tetrisShowDate = doc["tetrisShowDate"];
 if (!doc["tetrisDigitBounce"].isNull()) settings.tetrisDigitBounce = doc["tetrisDigitBounce"];
 if (!doc["tetrisSmoothGame"].isNull()) settings.tetrisSmoothGame = doc["tetrisSmoothGame"];
 if (!doc["asteroidsShowDate"].isNull()) settings.asteroidsShowDate = doc["asteroidsShowDate"];
 if (!doc["asteroidsTransparent"].isNull()) settings.asteroidsTransparent = doc["asteroidsTransparent"];
 if (!doc["dinoShowClouds"].isNull()) settings.dinoShowClouds = doc["dinoShowClouds"];
 if (!doc["dinoShowDate"].isNull()) settings.dinoShowDate = doc["dinoShowDate"];
 if (!doc["lifeShowDate"].isNull()) settings.lifeShowDate = doc["lifeShowDate"];
 if (!doc["lifeSmallClock"].isNull()) settings.lifeSmallClock = doc["lifeSmallClock"];
 if (!doc["lifeSmallCells"].isNull()) settings.lifeSmallCells = doc["lifeSmallCells"];
 if (!doc["dragonIdleTricks"].isNull()) settings.dragonIdleTricks = doc["dragonIdleTricks"];
 if (doc["weatherLat"].is<float>() && doc["weatherLon"].is<float>()) {
 float lat = doc["weatherLat"], lon = doc["weatherLon"];
 if (lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180) {
 settings.weatherLat = lat;
 settings.weatherLon = lon;
 }
 }
 if (!doc["weatherUseFahrenheit"].isNull()) settings.weatherUseFahrenheit = doc["weatherUseFahrenheit"];
 if (!doc["weatherLayout"].isNull()) settings.weatherLayout = doc["weatherLayout"];
 weatherSettingsChanged();
 if (memcmp(&ha, &settings.ha, sizeof(ha))) {
 settings.ha = ha;
 haSettingsChanged();
 }
 if (memcmp(&mqtt, &settings.mqtt, sizeof(mqtt))) {
 settings.mqtt = mqtt;
 mqttSettingsChanged();
 }
 mqttAnnounce();  // the device name or the screens on offer may be different
 settings.updateAuto = doc["updateAuto"] | settings.updateAuto;
 settings.printerAuto = doc["printerAuto"] | settings.printerAuto;
 settings.mediaAuto = doc["mediaAuto"] | settings.mediaAuto;
 settings.buttonStyles = doc["buttonStyles"] | settings.buttonStyles;
 settings.screenHold = constrain(doc["screenHold"] | (int)settings.screenHold, 5, 3600);
 if (doc["nightEnabled"].is<bool>()) {
 settings.nightEnabled = doc["nightEnabled"];
 haParseClock(doc["nightStart"], &settings.nightStart);
 haParseClock(doc["nightEnd"], &settings.nightEnd);
 } else if (doc["enableScheduledDimming"].is<bool>()) {  // exported before 2.0.1
 uint16_t from = 23 * 60, until = 7 * 60;
 haParseClock(doc["sleepStart"], &from);
 haParseClock(doc["sleepEnd"], &until);
 setNightFromLegacy(doc["enableScheduledDimming"], doc["dimStartHour"] | 22, doc["dimEndHour"] | 7,
                    doc["sleepEnabled"] | false, from, until);
 }
 if (!doc["tronShowGrid"].isNull()) settings.tronShowGrid = doc["tronShowGrid"];
 if (!doc["tronShowBorder"].isNull()) settings.tronShowBorder = doc["tronShowBorder"];
 // An imported file can carry anything, so clamp before persisting.
 validateSettings();

 // Save imported settings
 saveSettings();
 applyTimezone();
 ntpSynced = false; // Force NTP resync after config import

 // Imported config can change clockStyle. Reset every clock's animation
 // state so a previous in-flight animation doesn't carry stale time
 // override + queue residue into the new style.
 resetClockAnimationState();

 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(200, "application/json", "{\"success\":true,\"message\":\"Configuration imported successfully\"}");
 } else {
 server.sendHeader("Access-Control-Allow-Origin", "*");
 server.send(400, "application/json", "{\"success\":false,\"message\":\"No data received\"}");
 }
}
