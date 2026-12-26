/*
 * SmallOLED-PCMonitor - Main Entry Point
 *
 * ESP32-C3 with SSD1306/SH1106 OLED display
 * Animated clocks, weather and Home Assistant sensors
 */

// ========== User Configuration ==========
// Edit src/config/user_config.h to configure display type, WiFi, and I2C pins
#include "config/user_config.h"

// Use DEFAULT_DISPLAY_TYPE from user_config.h if DISPLAY_TYPE not already
// defined
#ifndef DISPLAY_TYPE
#define DISPLAY_TYPE DEFAULT_DISPLAY_TYPE
#endif

#include <Adafruit_GFX.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiManager.h>
#if DISPLAY_INTERFACE == 1
#include <SPI.h>
#else
#include <Wire.h>
#endif

#if DISPLAY_TYPE == 2
#include "display/ch1116.h"  // For 1.54" CH1116 (SH1106-compatible, 1-col offset)
#elif DISPLAY_TYPE == 1
#include <Adafruit_SH110X.h> // For 1.3" SH1106
#else
#include <Adafruit_SSD1306.h> // For 0.96" SSD1306
#endif
#include <ArduinoJson.h>
#include <Update.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <time.h>


#include "config/config.h"
#include "utils/utils.h"
#include "timezones.h"

// ========== External Objects ==========
extern WebServer server;         // Defined in web.cpp
extern Preferences preferences;  // Defined in settings.cpp

// ========== Display Object ==========
#if DISPLAY_TYPE == 2
  // CH1116 display (1.54", SH1106-compatible with corrected column offset)
  #if DISPLAY_INTERFACE == 1
    Adafruit_CH1116 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, SPI_DC_PIN, SPI_RST_PIN, SPI_CS_PIN);
  #else
    Adafruit_CH1116 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1, DISPLAY_I2C_CLOCK);
  #endif
  #define DISPLAY_WHITE SH110X_WHITE
  #define DISPLAY_BLACK SH110X_BLACK
#elif DISPLAY_TYPE == 1
  // SH1106 display
  #if DISPLAY_INTERFACE == 1
    Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, SPI_DC_PIN, SPI_RST_PIN, SPI_CS_PIN);
  #else
    Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1, DISPLAY_I2C_CLOCK);
  #endif
  #define DISPLAY_WHITE SH110X_WHITE
  #define DISPLAY_BLACK SH110X_BLACK
#else
  // SSD1306 display (also drives 2.42" SSD1309 panels via the same driver)
  #if DISPLAY_INTERFACE == 1
    Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, SPI_DC_PIN, SPI_RST_PIN, SPI_CS_PIN);
  #else
    Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1, DISPLAY_I2C_CLOCK);
  #endif
  #define DISPLAY_WHITE SSD1306_WHITE
  #define DISPLAY_BLACK SSD1306_BLACK
#endif

// ========== Global State ==========
Settings settings;
bool displayAvailable = false;
bool ntpSynced = false;
unsigned long lastNtpSyncTime = 0;
unsigned long wifiDisconnectTime = 0;
unsigned long nextDisplayUpdate = 0;
bool wifiConnected = false;  // WiFi connection status for icon display
#if VIZ_DEBUG_FB
float measuredFps = 0.0f;     // Frames/s actually pushed to the panel (debug builds only)
#endif

// ========== Forward Declarations ==========
// Redundant forward declarations removed (covered by headers)
int getOptimalRefreshRate();
// ========== Module Includes ==========
#include "display/display.h"
#include "clocks/clocks.h"
#include "clocks/clock_globals.h"
#include "clocks/screen_draw.h"
#include "network/network.h"
#include "web/web.h"
#include "weather/weather.h"
#include "homeassistant/homeassistant.h"
#include "screens/screens.h"
#include "update/updater.h"


// ========== Helper Functions ==========

const char* getResetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "POWERON";
    case ESP_RST_EXT:      return "EXT";
    case ESP_RST_SW:       return "SW";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT:      return "WDT";
    case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO:     return "SDIO";
    default:               return "UNKNOWN";
  }
}

// One non-blocking read of the system clock. getLocalTime(info, 0) cannot be
// used for this: it stamps millis(), then loops while elapsed <= budget, so a
// millisecond tick landing in between skips every attempt and reports failure.
// In a render loop that shows up as content vanishing for single frames.
bool peekLocalTime(struct tm *info) {
  time_t now;
  time(&now);
  localtime_r(&now, info);
  return info->tm_year > 120;
}

// Helper function to get time with short timeout
bool getTimeWithTimeout(struct tm *timeinfo, unsigned long timeout_ms) {
  if (!ntpSynced) {
    if (getLocalTime(timeinfo, timeout_ms)) {
      // Verify time is reasonable (year > 2020) before accepting
      if (timeinfo->tm_year > 120) { // tm_year is years since 1900
        ntpSynced = true;
        lastNtpSyncTime = millis();
        Serial.println("NTP successfully synchronized");
        return true;
      }
    }
    return false;
  }
  return getLocalTime(timeinfo, timeout_ms);
}

// Selectable clock styles, in the order the button walks them. Ids match
// AnimatedPixelClock so a style ported later keeps the same number on both
// devices; 4 is a legacy alias for 3 and 12, 13, 15 and 17 are that project's
// styles we have not ported, so neither appears here. 30 to 32 (Home
// Assistant) are ours, numbered clear of the ids that project is likely to use next.
const uint8_t CLOCK_STYLES[] = {0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 14, 16, 18, 19, 30, 31, 32};
const uint8_t CLOCK_STYLE_COUNT = sizeof(CLOCK_STYLES) / sizeof(CLOCK_STYLES[0]);

bool isValidClockStyle(uint8_t id) {
  if (id == 4) return true;  // legacy alias for Space Invaders
  for (uint8_t i = 0; i < CLOCK_STYLE_COUNT; i++) if (CLOCK_STYLES[i] == id) return true;
  return false;
}

// Weather needs a location and the Home Assistant screens a server before they
// can show anything, and the printer and media screens only have something to
// say at times. The button and the rotation skip them otherwise.
bool clockStyleReady(uint8_t id) {
  if (id == WEATHER_STYLE_ID) return weatherConfigured();
  if (id == HA_STYLE_ID) return haRoomConfigured();
  if (id == PRINTER_STYLE_ID) return printerBusy();
  if (id == MEDIA_STYLE_ID) return mediaPlaying();
  return true;
}

uint8_t nextClockStyle(uint8_t current) {
  for (uint8_t i = 0; i < CLOCK_STYLE_COUNT; i++) {
    if (CLOCK_STYLES[i] != current) continue;
    do i = (i + 1) % CLOCK_STYLE_COUNT; while (!clockStyleReady(CLOCK_STYLES[i]));
    return CLOCK_STYLES[i];
  }
  return CLOCK_STYLES[0];
}

// A style picked with the button is a real choice, so persist it the way
// the web form does - it used to live in RAM only and was lost on the next
// reboot. The write is held back until the taps stop, so stepping through the
// styles costs one flash write and never stalls the frame that shows the pick.
#define STYLE_SAVE_DELAY_MS 2000
static bool styleSavePending = false;
static uint8_t styleToSave = 0;
static unsigned long styleSaveAt = 0;

void advanceClockStyle() {
  settings.clockStyle = nextClockStyle(settings.clockStyle);
  resetClockAnimationState();
  styleSavePending = true;
  styleToSave = settings.clockStyle;
  styleSaveAt = millis();
  Serial.print("Button: Clock style -> ");
  Serial.println(settings.clockStyle);
}

// Dropped if the style changed again by other means (HTTP, demo, undo).
void flushStyleSave() {
  if (!styleSavePending || millis() - styleSaveAt < STYLE_SAVE_DELAY_MS) return;
  styleSavePending = false;
  if (settings.clockStyle == styleToSave) saveClockStyle();
}

#if TOUCH_BUTTON_ENABLED
void pollTouchTaps() {
  while (checkTouchButtonPressed()) pressScreenButton();
}
#endif

// Every style except Standard (1), Large (2) and Home Assistant moves between
// minute changes.
static bool isAnimatedClockStyle(uint8_t style) {
  return isValidClockStyle(style) && style != 1 && style != 2 &&
         (style != HA_STYLE_ID || settings.marioScreens);
}

static void displayUpdateScreen() {
  display.setTextColor(DISPLAY_WHITE);
  char line[24];
  snprintf(line, sizeof(line), "Updating to %s", updateLatest());
  centredText(SCREEN_WIDTH / 2, 16, line);
  drawBar(4, 30, SCREEN_WIDTH - 8, 9, updateProgress() / 100.0f);
  centredText(SCREEN_WIDTH / 2, 46, "Do not unplug");
}

// Returns optimal refresh rate in Hz for the selected clock
int getOptimalRefreshRate() {
  if (settings.refreshRateMode == 1) {
    // Manual mode - use user-specified rate
    return settings.refreshRateHz;
  }

  uint8_t style = activeScreenStyle();
  if (style == PRINTER_STYLE_ID || style == MEDIA_STYLE_ID) return 25;

  // Auto mode - boost while an animation is in motion
  if (settings.boostAnimationRefresh && style == settings.clockStyle && isAnimationActive()) return 60;
  // 20 Hz keeps character movement smooth; static clocks (Standard, Large,
  // Home Assistant) only need to follow the colon
  return isAnimatedClockStyle(style) ? 20 : 2;
}

// --- Clock screen rotation ---
// The rotation is a list of style:seconds pairs the user orders in the web UI,
// so durations are elapsed time rather than wall-clock 5-minute blocks.
#include "clocks/cycle_config.h"

bool clockStyleInUse(uint8_t id) {
  if (settings.clockStyle == id) return true;
  if (settings.clockStyle != 9) return false;
  CycleEntry entries[CYCLE_COUNT];
  if (!parseCycleConfig(settings.cycleConfig, entries)) return true;
  for (unsigned i = 0; i < CYCLE_COUNT; ++i)
    if (entries[i].style == id && entries[i].seconds) return true;
  return false;
}

// Animated clocks fire their minute-change animation at :56 and it runs on into
// the next minute, so switching the instant a duration expires clipped the
// animation. Hold the switch back while one is in flight. The cap counts from the
// animation's own start, not from the end of the duration: an hour change runs
// 10-20 s on Tetris, Dino and Snake (32 s for Snake at its slowest), and a stuck
// animation still can't wedge the rotation.
const uint32_t CYCLE_ANIM_MAX_MS = 45000;

void cycleClockScreens() {
    static char previous[sizeof(settings.cycleConfig)] = "";
    static CycleEntry entries[CYCLE_COUNT];
    static unsigned index = 0;
    static uint32_t started = 0, lastRendered = 0;
    static int lastStyle = -1;

    uint32_t now = millis();

    // Reparse when the config changes, and when the rotation was not the active
    // renderer for a while - leaving and re-entering style 9 restarts it.
    if (strcmp(previous, settings.cycleConfig) || now - lastRendered > 2000) {
        if (!parseCycleConfig(settings.cycleConfig, entries))
            parseCycleConfig(CYCLE_DEFAULT, entries);
        strcpy(previous, settings.cycleConfig);
        index = 0;
        started = now;
    }
    lastRendered = now;

    uint32_t elapsed = now - started;
    bool animating = time_overridden && now - time_override_start < CYCLE_ANIM_MAX_MS;
    if (entries[index].seconds && elapsed >= entries[index].seconds * 1000UL && !animating) {
        index = (index + 1) % CYCLE_COUNT;
        started = now;
    }

    // Skip disabled entries and styles that are not set up yet.
    // parseCycleConfig guarantees at least one is enabled.
    for (unsigned n = 0; n < CYCLE_COUNT && (!entries[index].seconds ||
         !clockStyleReady(entries[index].style)); ++n) {
        index = (index + 1) % CYCLE_COUNT;
        started = now;
    }

    if (lastStyle != entries[index].style) {
        resetClockAnimationState();
        lastStyle = entries[index].style;
    }

    // Each draw function handles the no-time case with its own message.
    switch (entries[index].style) {
        case 0: displayClockWithMario(); break;
        case 1: displayStandardClock(); break;
        case 2: displayLargeClock(); break;
        case 3: displayClockWithSpaceInvader(); break;
        case 5: displayClockWithPong(); break;
        case 6: displayClockWithPacman(); break;
        case 7: displayClockWithSnake(); break;
        case 8: displayClockWithTetris(); break;
        case 10: displayClockWithAsteroids(); break;
        case 11: displayClockWithDino(); break;
        case 14: displayClockWithWeather(); break;
        case 16: displayClockWithTron(); break;
        case 18: displayClockWithLife(); break;
        case 19: displayClockWithDragonBall(); break;
        case 30: displayClockWithHomeAssistant(); break;
        case 31: displayPrinterScreen(); break;
        case 32: displayMediaScreen(); break;
    }
}

// ========== setup() ==========
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.printf("Boot reason: %s\n", getResetReasonName());

  // Load settings from flash
  loadSettings();

  // Initialize display
  displayAvailable = initDisplay();

  // Apply saved brightness setting
  if (displayAvailable) {
    applyDisplayBrightness();
  }

#if LED_PWM_ENABLED
  // Initialize LED PWM night light
  initLEDPWM();
  setLEDBrightness(settings.ledBrightness);
#endif

  if (!displayAvailable) {
    Serial.println("WARNING: Display not available, continuing without display");
  } else {
    display.clearDisplay();
    display.setTextColor(DISPLAY_WHITE);
    display.setTextSize(1);
    display.setCursor(10, 20);
    display.println("SmallOLED");
    display.setCursor(10, 35);
    display.println("Starting...");
    display.display();
  }

  // Check if hardcoded WiFi credentials are provided
  bool useManualWiFi = (strlen(HARDCODED_WIFI_SSID) > 0);

  if (useManualWiFi) {
    Serial.println("\n*** USING HARDCODED WIFI CREDENTIALS ***");
    if (!connectManualWiFi(HARDCODED_WIFI_SSID, HARDCODED_WIFI_PASSWORD)) {
      Serial.println("Manual WiFi connection failed!");
      Serial.println("Falling back to WiFiManager portal...");
      useManualWiFi = false;
    }
  }

#if BLE_SETUP_ENABLED
  // BLE provisioning path: fast-connect with saved creds, or BLE, or AP mode fallback
  bool bleHandled = false;
  if (!useManualWiFi) {
    if (tryConnectSavedWiFi()) {
      // Saved credentials worked — set up mDNS directly (skip WiFiManager)
      WiFi.setTxPower(WIFI_STA_TX_POWER);
      initMDNS();
      bleHandled = true;
    } else if (runBleProvisioning()) {
      // BLE provisioning succeeded — WiFi already connected inside runBleProvisioning()
      WiFi.setTxPower(WIFI_STA_TX_POWER);
      initMDNS();
      bleHandled = true;
    }
    // If neither worked: bleHandled = false → initNetwork() below (AP mode fallback)
  }
  if (!bleHandled && !useManualWiFi) {
    initNetwork();
  }
#else
  if (!useManualWiFi) {
    initNetwork();
  }
#endif

  // Keep the radio awake: WiFi modem sleep delays inbound ACKs to the beacon
  // interval, which stalls large web-page transfers for seconds. Power draw
  // is irrelevant next to the LED matrix.
  WiFi.setSleep(false);

  // Initialize NTP
  initNTP();

  // Apply the dimming schedule as soon as there is a clock to evaluate it
  // against. Boot brightness above is applied before WiFi/NTP, so without this
  // a restart inside a scheduled-off window lit the panel until the first
  // periodic check a minute later.
  refreshDisplayBrightnessNow();

  // Initialize WiFi connection status flag
  wifiConnected = (WiFi.status() == WL_CONNECTED);

  // Configure hardware watchdog timer
  esp_task_wdt_init(15, true);
  esp_task_wdt_add(NULL);

  // Setup web server
  setupWebServer();

#if TOUCH_BUTTON_ENABLED
  // Initialize touch button
  initTouchButton();
#endif

  // Show IP address for 5 seconds (configurable via web interface). Skipped
  // when the schedule wants the panel dark, so a restart at night does not
  // light the room for five seconds.
  if (displayAvailable && settings.showIPAtBoot && !scheduledDisplayIsOff()) {
    displayConnected();
    delay(5000);
  }
}

// ========== loop() ==========
void loop() {
  // Feed watchdog
  esp_task_wdt_reset();

#if TOUCH_BUTTON_ENABLED
  updateTemporaryDisplayWake();
#endif

  // Check and apply scheduled brightness (time-based dimming)
  checkScheduledBrightness();

  // Handle web server requests
  server.handleClient();

  updateLoop();
  // The download needs the memory more than the screens need fresh data
  bool updating = updateState() == UPDATE_INSTALLING;
  if (!updating) {
    weatherLoop();
    haLoop();
  }
  screensLoop();

#if TOUCH_BUTTON_ENABLED
  // Handle touch button gestures
#if LED_PWM_ENABLED
  handleTouchLED(); // Hold > 1s: ramp LED brightness up/down
#endif
  // Taps: next clock style
  pollTouchTaps();
#endif
  flushStyleSave();

  // Retry NTP sync periodically if not synced
  if (!ntpSynced && millis() - lastNtpSyncTime > 30000) {
    struct tm timeinfo;
    if (peekLocalTime(&timeinfo)) {
      ntpSynced = true;
      lastNtpSyncTime = millis();
      Serial.println("NTP sync successful (retry)");
    } else {
      applyTimezone();  // SNTP client might be dead - restart it
      Serial.println("NTP retry: restarted SNTP client");
    }
    lastNtpSyncTime = millis();
  }

  // Periodic NTP re-sync even when already synced (safety net). SNTP keeps the
  // system clock valid between refreshes, so refresh the timezone/SNTP client
  // without clearing ntpSynced - dropping it would needlessly re-anchor the
  // clocks (below) every hour and could flash "Syncing time..." for a frame.
  if (ntpSynced && millis() - lastNtpSyncTime > NTP_RESYNC_INTERVAL) {
    applyTimezone();
    lastNtpSyncTime = millis();
    Serial.println("Periodic NTP re-sync triggered");
  }

  // Re-anchor the animated clocks when NTP first becomes valid (or after a
  // reconnect resync). At boot the clocks seed displayed_hour/min with a 00:00
  // fallback; if the first sync lands inside a clock's minute-change window the
  // animation advances from 00:00 instead of jumping to the real time, leaving
  // the clock stuck near 00:00 until a reboot or clock-cycle. Resetting the
  // animation state clears the stale time override, and syncDisplayedTime()
  // forces displayed_hour/min to match reality.
  static bool prevNtpSynced = false;
  if (ntpSynced && !prevNtpSynced) {
    resetClockAnimationState();
    struct tm now_tm;
    if (getLocalTime(&now_tm, 10)) {
      syncDisplayedTime(&now_tm);
    }
    // Time just became usable - settle the dimming schedule now rather than
    // waiting for the next periodic check.
    refreshDisplayBrightnessNow();
  }
  prevNtpSynced = ntpSynced;

  // Display update with adaptive refresh rate
  int targetHz = getOptimalRefreshRate();
  unsigned long frameInterval = 1000 / targetHz;

  static bool clockWasShown = false;
  if (!displayAvailable || isDisplayForcedOff()) clockWasShown = false;

  if (millis() >= nextDisplayUpdate && displayAvailable && !isDisplayForcedOff()) {
    nextDisplayUpdate = millis() + frameInterval;

    display.clearDisplay();

    // The clocks only advance displayed_hour/min while they are drawn, so
    // coming back from display-off or another screen they hold a stale time.
    static uint8_t shownStyle = 255;
    uint8_t style = activeScreenStyle();
    if (style != shownStyle) clockWasShown = false;
    shownStyle = style;
    if (!clockWasShown) {
      resetClockAnimationState();
      struct tm now_tm;
      if (peekLocalTime(&now_tm)) syncDisplayedTime(&now_tm);
    }
    if (updating) displayUpdateScreen();
    else switch (style) {
    case 0:
      displayClockWithMario();
      break;
    case 1:
      displayStandardClock();
      break;
    case 2:
      displayLargeClock();
      break;
    case 3:
    case 4:
      displayClockWithSpaceInvader();
      break;
    case 5:
      displayClockWithPong();
      break;
    case 6:
      displayClockWithPacman();
      break;
    case 7:
      displayClockWithSnake();
      break;
    case 8:
      displayClockWithTetris();
      break;
    case 9:
      cycleClockScreens();
      break;
    case 10:
      displayClockWithAsteroids();
      break;
    case 11:
      displayClockWithDino();
      break;
    case 14:
      displayClockWithWeather();
      break;
    case 16:
      displayClockWithTron();
      break;
    case 18:
      displayClockWithLife();
      break;
    case 19:
      displayClockWithDragonBall();
      break;
    case 30:
      displayClockWithHomeAssistant();
      break;
    case 31:
      displayPrinterScreen();
      break;
    case 32:
      displayMediaScreen();
      break;
    default:
      displayStandardClock();
      break;
    }
    clockWasShown = !updating;

    display.display();

#if VIZ_DEBUG_FB
    // Frames actually pushed to the panel over the last second. The frame loop
    // is bus-limited, so the configured refresh rate is an upper bound and not
    // a promise - this is the only honest way to know what the panel does.
    {
      static unsigned long fpsWindowStart = 0;
      static uint16_t fpsFrames = 0;
      fpsFrames++;
      unsigned long nowMs = millis();
      if (nowMs - fpsWindowStart >= 1000) {
        measuredFps = fpsFrames * 1000.0f / (nowMs - fpsWindowStart);
        fpsFrames = 0;
        fpsWindowStart = nowMs;
      }
    }
#endif
  }

  // WiFi reconnection handling
  handleWiFiReconnection();
}
