/*
 * SmallOLED-PCMonitor - Settings Module
 *
 * Load and save settings to ESP32 Preferences (flash storage).
 */

#include "settings.h"
#include "../config/config.h"
#include "../timezones.h"
#include "../utils/utils.h"
#include "../clocks/cycle_config.h"
#include <Preferences.h>

Preferences preferences;

uint8_t sanitizeBrightnessValue(uint8_t value) {
#if TOUCH_BUTTON_ENABLED
  return value;
#else
  return value == 0 ? 1 : value;
#endif
}

bool isZeroBrightnessAllowed() {
#if TOUCH_BUTTON_ENABLED
  return true;
#else
  return false;
#endif
}

void sanitizeBrightnessSettings() {
  settings.displayBrightness = sanitizeBrightnessValue(settings.displayBrightness);
  settings.dimBrightness = sanitizeBrightnessValue(settings.dimBrightness);
}

void setStyleFromIdleScreen(int idleScreen, int seconds) {
  if (settings.clockStyle > 30) settings.clockStyle = 0;  // printer or player, in 2.0.0 to 2.1.1
  if (idleScreen == 1) settings.clockStyle = 30;
  if (idleScreen != 2 || settings.clockStyle == 30) return;
  // The clock and the room in turn
  seconds = constrain(seconds, 5, 3600);
  CycleEntry entries[CYCLE_COUNT];
  bool rotation = settings.clockStyle == 9 && parseCycleConfig(settings.cycleConfig, entries);
  uint8_t clock = settings.clockStyle == 4 ? 3 : settings.clockStyle;
  for (unsigned i = 0; i < CYCLE_COUNT; i++) {
    if (!rotation) entries[i] = {CYCLE_STYLES[i], (uint16_t)(CYCLE_STYLES[i] == clock ? seconds : 0)};
    if (entries[i].style == 30) entries[i].seconds = seconds;
  }
  writeCycleConfig(entries, settings.cycleConfig, sizeof(settings.cycleConfig));
  settings.clockStyle = 9;
}

void setNightFromLegacy(bool dimOn, uint8_t dimStart, uint8_t dimEnd, bool sleepOn,
                        uint16_t sleepStart, uint16_t sleepEnd) {
  settings.nightEnabled = dimOn || sleepOn;
  settings.nightStart = sleepOn ? sleepStart : dimStart % 24 * 60;
  settings.nightEnd = sleepOn ? sleepEnd : dimEnd % 24 * 60;
  // Sleep on its own never dimmed: full brightness with the lights on, and off
  // by the clock alone without any lights
  if (sleepOn && !settings.ha.lightEntities[0]) settings.dimBrightness = sanitizeBrightnessValue(0);
  else if (sleepOn && !dimOn) settings.dimBrightness = settings.displayBrightness;
}

void loadSettings() {
  // Try to open preferences namespace (create if doesn't exist)
  if (!preferences.begin("pcmonitor",
                         false)) { // Read-write mode to create if needed
    Serial.println("WARNING: Failed to open preferences, using defaults");
    // Initialize with defaults
    settings.clockStyle = 0;
    strcpy(settings.cycleConfig, CYCLE_DEFAULT);
    settings.gmtOffset = 60;  // GMT+1 (Central European)
    settings.daylightSaving = true;
    strcpy(settings.timezoneString, "CET-1CEST,M3.5.0/02:00,M10.5.0/03:00"); // Default: Central European
    settings.use24Hour = true;
    settings.dateFormat = 0;
    strcpy(settings.deviceName, "smalloled");
    settings.colonBlinkMode = 1;         // Default: Blink
    settings.colonBlinkRate = 10; // Default: 1.0 Hz (10 = 1.0Hz in tenths)
    settings.refreshRateMode = 0; // Default: Auto
    settings.refreshRateHz = 10;  // Default manual rate: 10 Hz
    settings.boostAnimationRefresh =
        true;                        // Default: Enable smooth animation boost
    settings.displayBrightness = sanitizeBrightnessValue(255);
#if TOUCH_BUTTON_ENABLED
    settings.touchButtonPin = TOUCH_BUTTON_PIN;
#endif
    settings.nightEnabled = false;
    settings.nightStart = 23 * 60;
    settings.nightEnd = 7 * 60;
    settings.dimBrightness = sanitizeBrightnessValue(50);
    settings.marioBounceHeight = 35; // Default: 3.5 (35 = 3.5 in tenths)
    settings.marioBounceSpeed = 6;   // Default: 0.6 (6 = 0.6 in tenths)
    settings.marioSmoothAnimation = false; // Default: 2-frame animation
    settings.marioWalkSpeed = 20;    // Default: 2.0 (20 = 2.0 in tenths)
    settings.pongBallSpeed = 18;     // Default: 18 (1.125 px/frame)
    settings.pongBounceStrength = 3; // Default: 0.3 (3 = 0.3 in tenths)
    settings.pongBounceDamping = 85; // Default: 0.85 (85 = 0.85 in hundredths)
    settings.pongPaddleWidth = 20;   // Default: 20 pixels
    settings.pongHorizontalBounce = true; // Default: enabled
    settings.spaceCharacterType = 1; // Default: Ship (1 = Ship, 0 = Invader)
    settings.spacePatrolSpeed = 5;   // Default: 0.5 (5 = 0.5 in tenths)
    settings.spaceAttackSpeed = 25;  // Default: 2.5 (25 = 2.5 in tenths)
    settings.spaceLaserSpeed = 40;   // Default: 4.0 (40 = 4.0 in tenths)
    settings.spaceExplosionGravity = 5; // Default: 0.5 (5 = 0.5 in tenths)
    Serial.println("Settings initialized with defaults");
    return;
  }

  // Check if this is a fresh namespace (no settings saved yet)
  if (!preferences.isKey("clockStyle")) {
    Serial.println(
        "Fresh preferences namespace detected, initializing with defaults...");
    // Write defaults to NVS
    preferences.putInt("clockStyle", 0);
    preferences.putInt("gmtOffset", 60); // GMT+1 (Central European)
    preferences.putBool("dst", true);
    preferences.putString("tz", "CET-1CEST,M3.5.0/02:00,M10.5.0/03:00"); // Default: Central European
    preferences.putBool("use24Hour", true);
    preferences.putInt("dateFormat", 0);
    preferences.putUChar("colonBlink", 1);    // Default: Blink
    preferences.putUChar("colonRate", 10);    // Default: 1.0 Hz
    preferences.putUChar("refreshMode", 0);   // Default: Auto
    preferences.putUChar("refreshHz", 10);    // Default: 10 Hz
    preferences.putBool("boostAnim", true);   // Default: Enable animation boost
    preferences.putUChar("brightness", sanitizeBrightnessValue(255));
    preferences.putUChar("dimBright", sanitizeBrightnessValue(50));
    preferences.putUChar("marioBnceH", 35);   // Default: 3.5
    preferences.putUChar("marioBnceS", 6);    // Default: 0.6
    preferences.putBool("marioSmooth", false); // Default: 2-frame animation
    preferences.putUChar("marioWalkSpd", 20); // Default: 2.0
    preferences.putBool("marioEnctr", false); // Default: no idle encounters
    preferences.putUChar("marioEncFrq", 1);   // Default: Normal frequency
    preferences.putUChar("marioEncSpd", 1);   // Default: Normal speed
    preferences.putUChar("pongBallSpd", 18);  // Default: 18
    preferences.putUChar("pongBncStr", 3);    // Default: 0.3
    preferences.putUChar("pongBncDmp", 85);   // Default: 0.85
    preferences.putUChar("pongPadWid", 20);   // Default: 20
    preferences.putUChar("spaceChar", 1);     // Default: Ship
    preferences.putUChar("spacePatrol", 5);   // Default: 0.5
    preferences.putUChar("spaceAttack", 25);  // Default: 2.5
    preferences.putUChar("spaceLaser", 40);   // Default: 4.0
    preferences.putUChar("spaceExpGrv", 5);   // Default: 0.5

    Serial.println("Default settings written to NVS");
  }

  settings.clockStyle = preferences.getInt("clockStyle", 0); // Default: Mario

  // An unparsable rotation - hand-edited, or written by a firmware whose style
  // list has since changed beyond repair - falls back to the stock order.
  strcpy(settings.cycleConfig, CYCLE_DEFAULT);
  String cycle = preferences.getString("cycleConfig", CYCLE_DEFAULT);
  CycleEntry checkedCycle[CYCLE_COUNT];
  char stored[sizeof(settings.cycleConfig)] = "";
  if (cycle.length() < sizeof(stored)) strcpy(stored, cycle.c_str());
  dropHomeScreens(stored);
  if (parseCycleConfig(stored, checkedCycle)) strcpy(settings.cycleConfig, stored);

  if (preferences.isKey("idleScreen") || settings.clockStyle > 30) {
    setStyleFromIdleScreen(preferences.getUChar("idleScreen", 0), preferences.getUShort("idleSeconds", 30));
    // At once, because a press of the button saves the clock style on its own
    preferences.putInt("clockStyle", settings.clockStyle);
    preferences.putString("cycleConfig", settings.cycleConfig);
    preferences.remove("idleScreen");
    preferences.remove("idleSeconds");
  }
  settings.readingStyles = preferences.getUInt("readings", 0);

  // gmtOffset migration: convert old hours to new minutes format
  int loadedOffset = preferences.getInt("gmtOffset", 60);
  if (loadedOffset >= -12 && loadedOffset <= 14 && loadedOffset != 0) {
    // Old format (hours): convert to minutes
    settings.gmtOffset = loadedOffset * 60;
    preferences.putInt("gmtOffset", settings.gmtOffset); // Save new format
  } else {
    settings.gmtOffset = loadedOffset; // Already in minutes
  }

  settings.daylightSaving = preferences.getBool("dst", true);  // Default: true

  // Timezone migration: migrate from old gmtOffset + dst to new timezoneString
  if (preferences.isKey("tz")) {
    // New format exists, load it
    String loadedTz = preferences.getString("tz", "");
    if (loadedTz.length() > 0) {
      strncpy(settings.timezoneString, loadedTz.c_str(), 63);
      settings.timezoneString[63] = '\0';
      settings.timezoneIndex = preferences.getUChar("tzIdx", 255);

      // Auto-heal: if the user picked a region from the dropdown (a valid
      // index was stored), re-derive the POSIX string from the current
      // database. This lets corrected DST/offset rules (e.g. Turkey now
      // UTC+3) take effect after a firmware update without the user having
      // to re-select. Migrated or imported configs use index 255 and keep
      // their stored string untouched.
      if (settings.timezoneIndex < 255) {
        size_t tzCount = 0;
        const TimezoneRegion* regions = getSupportedTimezones(&tzCount);
        if (settings.timezoneIndex < tzCount) {
          strncpy(settings.timezoneString, regions[settings.timezoneIndex].posixString, 63);
          settings.timezoneString[63] = '\0';
          settings.gmtOffset = regions[settings.timezoneIndex].gmtOffsetMinutes;
        }
      }

      Serial.printf("Loaded timezone string: %s (index: %d)\n", settings.timezoneString, settings.timezoneIndex);
    } else {
      // Key exists but empty, set default
      strcpy(settings.timezoneString, "CET-1CEST,M3.5.0/02:00,M10.5.0/03:00");
    }
  } else {
    // Old format: migrate to default timezone based on gmtOffset
    const char* defaultTz = getDefaultTimezoneForOffset(settings.gmtOffset);
    if (defaultTz != nullptr) {
      strncpy(settings.timezoneString, defaultTz, 63);
      settings.timezoneString[63] = '\0';
      // Save new format
      preferences.putString("tz", settings.timezoneString);
      Serial.printf("Migrated gmtOffset %d + DST %d to timezone: %s\n",
                    settings.gmtOffset, settings.daylightSaving, settings.timezoneString);
    } else {
      // No automatic mapping available, default to UTC
      strcpy(settings.timezoneString, "UTC0");
      Serial.printf("Warning: No automatic timezone for gmtOffset %d, defaulting to UTC\n",
                    settings.gmtOffset);
    }
  }

  settings.use24Hour = preferences.getBool("use24Hour", true); // Default: 24h
  settings.dateFormat =
      preferences.getInt("dateFormat", 0); // Default: DD/MM/YYYY
  settings.colonBlinkMode =
      preferences.getUChar("colonBlink", 1); // Default: Blink
  settings.colonBlinkRate =
      preferences.getUChar("colonRate", 10); // Default: 1.0 Hz
  settings.refreshRateMode =
      preferences.getUChar("refreshMode", 0); // Default: Auto
  settings.refreshRateHz =
      preferences.getUChar("refreshHz", 10); // Default: 10 Hz
  settings.boostAnimationRefresh =
      preferences.getBool("boostAnim", true); // Default: Enable
  settings.displayBrightness =
      preferences.getUChar("brightness", 255); // Default: 255 (max)
  settings.dimBrightness =
      preferences.getUChar("dimBright", 50); // Default: ~20% (50/255)
#if LED_PWM_ENABLED
  settings.ledEnabled = preferences.getBool("ledEnabled", false); // Default: Off
  settings.ledBrightness = preferences.getUChar("ledBright", 128); // Default: 50%
#endif
#if TOUCH_BUTTON_ENABLED
  settings.touchButtonPin = preferences.getUChar("touchPin", TOUCH_BUTTON_PIN);
  if (!isValidTouchPin(settings.touchButtonPin)) {
    // A config imported from a different board revision, or a build whose pin
    // assignments moved, can name a pin this firmware cannot use.
    Serial.print("WARNING: saved touch pin GPIO ");
    Serial.print(settings.touchButtonPin);
    Serial.print(" is not usable, falling back to GPIO ");
    Serial.println(TOUCH_BUTTON_PIN);
    settings.touchButtonPin = TOUCH_BUTTON_PIN;
  }
#endif
  settings.marioBounceHeight =
      preferences.getUChar("marioBnceH", 35); // Default: 3.5
  settings.marioBounceSpeed =
      preferences.getUChar("marioBnceS", 6); // Default: 0.6
  settings.marioSmoothAnimation =
      preferences.getBool("marioSmooth", false); // Default: 2-frame
  settings.marioWalkSpeed =
      preferences.getUChar("marioWalkSpd", 20); // Default: 2.0
  settings.marioIdleEncounters =
      preferences.getBool("marioEnctr", false); // Default: disabled
  settings.marioEncounterFreq =
      preferences.getUChar("marioEncFrq", 1); // Default: Normal
  settings.marioEncounterSpeed =
      preferences.getUChar("marioEncSpd", 1); // Default: Normal
  settings.pongBallSpeed =
      preferences.getUChar("pongBallSpd", 18); // Default: 18
  settings.pongBounceStrength =
      preferences.getUChar("pongBncStr", 3); // Default: 0.3
  settings.pongBounceDamping =
      preferences.getUChar("pongBncDmp", 85); // Default: 0.85
  settings.pongPaddleWidth =
      preferences.getUChar("pongPadWid", 20); // Default: 20
  settings.pongHorizontalBounce =
      preferences.getBool("pongHorizBnc", true); // Default: true
  settings.pacmanSpeed =
      preferences.getUChar("pacmanSpeed", 10); // Default: 1.0 patrol speed
  settings.pacmanEatingSpeed =
      preferences.getUChar("pacmanEatSpeed", 20); // Default: 2.0 eating speed
  settings.pacmanMouthSpeed =
      preferences.getUChar("pacmanMouthSpd", 10); // Default: 1.0 Hz (shortened key name)
  settings.pacmanPelletCount =
      preferences.getUChar("pacmanPellCount", 8); // Default: 8 (shortened key name)
  settings.pacmanPelletRandomSpacing =
      preferences.getBool("pacmanPellRand", true); // Default: true (shortened key name)
  settings.pacmanBounceEnabled =
      preferences.getBool("pacmanBounce", true); // Default: true
  settings.spaceCharacterType =
      preferences.getUChar("spaceChar", 1); // Default: Ship
  settings.spacePatrolSpeed =
      preferences.getUChar("spacePatrol", 5); // Default: 0.5
  settings.spaceAttackSpeed =
      preferences.getUChar("spaceAttack", 25); // Default: 2.5
  settings.spaceLaserSpeed =
      preferences.getUChar("spaceLaser", 40); // Default: 4.0
  settings.spaceExplosionGravity =
      preferences.getUChar("spaceExpGrv", 5); // Default: 0.5
  settings.snakeSpeed =
      preferences.getUChar("snakeSpeed", 12); // Default: 1.2 px/frame
  settings.snakeLength =
      preferences.getUChar("snakeLen", 8); // Default: 8 segments
  settings.snakeWallBorder =
      preferences.getBool("snakeBorder", false); // Default: no frame
  settings.snakeShowDate =
      preferences.getBool("snakeDate", false); // Default: hidden (centred clock)
  settings.tetrisFallSpeed =
      preferences.getUChar("tetFallSpd", 12); // Default: 1.2
  settings.tetrisBlockStyle =
      preferences.getUChar("tetBlockSty", 0); // Default: LCD grid
  settings.tetrisIdleTumble =
      preferences.getBool("tetIdleTmbl", true); // Default: on
  settings.tetrisAnimStyle =
      preferences.getUChar("tetAnimSty", 1); // Default: falling dots
  settings.tetrisShowDate =
      preferences.getBool("tetShowDate", true); // Default: show date
  settings.tetrisDatePosition =
      preferences.getUChar("tetDatePos", 1); // Default: bottom
  settings.tetrisDotSpeed =
      preferences.getUChar("tetDotSpd", 12); // Default: 1.2
  settings.tetrisDotOrder =
      preferences.getUChar("tetDotOrd", 0); // Default: bottom-up
  settings.tetrisDigitBounce =
      preferences.getBool("tetBounce", true); // Default: bounce on
  settings.tetrisSmoothGame =
      preferences.getBool("tetSmooth", false); // Default: real-game (off)
  settings.asteroidsShipSpeed =
      preferences.getUChar("astShipSpd", 12); // Default: 1.2
  settings.asteroidsRockCount =
      preferences.getUChar("astRocks", 2); // Default: 2 rocks
  settings.asteroidsRockSpeed =
      preferences.getUChar("astRockSpd", 8); // Default: 0.8
  settings.asteroidsShowDate =
      preferences.getBool("astDate", false); // Default: hidden (centred clock)
  settings.asteroidsTransparent =
      preferences.getBool("astTransp", true); // Default: transparent digits
  settings.tronBikeStyle = preferences.getUChar("tronBike", 0);
  settings.tronShowGrid = preferences.getBool("tronGrid", true);
  settings.tronShowBorder = preferences.getBool("tronBorder", true);

  settings.dinoSpeed =
      preferences.getUChar("dinoSpeed", 12); // Default: 1.2
  settings.dinoCactusFreq =
      preferences.getUChar("dinoCactus", 1); // Default: normal
  settings.dinoShowClouds =
      preferences.getBool("dinoClouds", true); // Default: clouds on
  settings.dinoShowDate =
      preferences.getBool("dinoDate", false); // Default: hidden (centred clock)
  settings.lifeSpeed = preferences.getUChar("lifeSpeed", 8);
  settings.lifeDensity = preferences.getUChar("lifeDensity", 1);
  settings.lifeShowDate = preferences.getBool("lifeDate", false);
  settings.lifeSmallClock = preferences.getBool("lifeSmall", false);
  settings.lifeSmallCells = preferences.getBool("lifeCells", false);
  settings.lifeClockPos = preferences.getUChar("lifePos", 0);
  settings.dragonIdleTricks = preferences.getBool("dbTricks", true);
  settings.weatherLat = preferences.getFloat("weatherLat", 0);
  settings.weatherLon = preferences.getFloat("weatherLon", 0);
  settings.weatherUseFahrenheit = preferences.getBool("weatherF", false);
  settings.weatherLayout = preferences.getUChar("weatherLay", 0);
  if (settings.weatherLayout > 4) settings.weatherLayout = 0;
  // Buffers stay empty when a key is missing
  settings.ha = {};
  preferences.getString("haHost", settings.ha.host, sizeof(settings.ha.host));
  settings.ha.port = preferences.getUShort("haPort", HA_DEFAULT_PORT);
  preferences.getString("haToken", settings.ha.token, sizeof(settings.ha.token));
  preferences.getString("haTemp", settings.ha.tempEntity, sizeof(settings.ha.tempEntity));
  preferences.getString("haHum", settings.ha.humEntity, sizeof(settings.ha.humEntity));
  preferences.getString("haPrinter", settings.ha.printerEntity, sizeof(settings.ha.printerEntity));
  preferences.getString("haMedia", settings.ha.mediaEntity, sizeof(settings.ha.mediaEntity));
  preferences.getString("haLights", settings.ha.lightEntities, sizeof(settings.ha.lightEntities));
  settings.mqtt = {};
  preferences.getString("mqttHost", settings.mqtt.host, sizeof(settings.mqtt.host));
  settings.mqtt.port = preferences.getUShort("mqttPort", MQTT_DEFAULT_PORT);
  preferences.getString("mqttUser", settings.mqtt.user, sizeof(settings.mqtt.user));
  preferences.getString("mqttPass", settings.mqtt.password, sizeof(settings.mqtt.password));
  settings.displayOn = preferences.getBool("dispOn", true);
  settings.printerAuto = preferences.getBool("printerAuto", true);
  settings.mediaAuto = preferences.getBool("mediaAuto", true);
  settings.buttonStyles = preferences.getBool("buttonStyles", false);
  settings.screenHold = preferences.getUShort("screenHold", 120);
  settings.updateAuto = preferences.getBool("updAuto", true);
  if (preferences.isKey("nightOn")) {
    settings.nightEnabled = preferences.getBool("nightOn", false);
    settings.nightStart = preferences.getUShort("nightStart", 23 * 60);
    settings.nightEnd = preferences.getUShort("nightEnd", 7 * 60);
  } else {
    setNightFromLegacy(preferences.getBool("schedDim", false), preferences.getUChar("dimStart", 23),
                       preferences.getUChar("dimEnd", 7), preferences.getBool("sleepOn", false),
                       preferences.getUShort("sleepStart", 23 * 60),
                       preferences.getUShort("sleepEnd", 7 * 60));
  }

  bool brightnessSettingsSanitized = false;
  uint8_t sanitizedDisplayBrightness =
      sanitizeBrightnessValue(settings.displayBrightness);
  if (sanitizedDisplayBrightness != settings.displayBrightness) {
    settings.displayBrightness = sanitizedDisplayBrightness;
    brightnessSettingsSanitized = true;
  }

  uint8_t sanitizedDimBrightness = sanitizeBrightnessValue(settings.dimBrightness);
  if (sanitizedDimBrightness != settings.dimBrightness) {
    settings.dimBrightness = sanitizedDimBrightness;
    brightnessSettingsSanitized = true;
  }

  // Load network configuration
  String loadedDeviceName = preferences.getString("deviceName", "smalloled");
  strncpy(settings.deviceName, loadedDeviceName.c_str(), 31);
  settings.deviceName[31] = '\0';
  settings.showIPAtBoot =
      preferences.getBool("showIPBoot", true); // Default: Show IP at startup
  settings.useStaticIP =
      preferences.getBool("useStaticIP", false); // Default: DHCP
  String loadedIP = preferences.getString("staticIP", "192.168.1.100");
  String loadedGW = preferences.getString("gateway", "192.168.1.1");
  String loadedSN = preferences.getString("subnet", "255.255.255.0");
  String loadedDNS1 = preferences.getString("dns1", "8.8.8.8");
  String loadedDNS2 = preferences.getString("dns2", "8.8.4.4");

  strncpy(settings.staticIP, loadedIP.c_str(), 15);
  settings.staticIP[15] = '\0';
  strncpy(settings.gateway, loadedGW.c_str(), 15);
  settings.gateway[15] = '\0';
  strncpy(settings.subnet, loadedSN.c_str(), 15);
  settings.subnet[15] = '\0';
  strncpy(settings.dns1, loadedDNS1.c_str(), 15);
  settings.dns1[15] = '\0';
  strncpy(settings.dns2, loadedDNS2.c_str(), 15);
  settings.dns2[15] = '\0';

  // NTP servers (custom, with defaults)
  String loadedNtp1 = preferences.getString("ntpServer1", "pool.ntp.org");
  String loadedNtp2 = preferences.getString("ntpServer2", "time.nist.gov");
  strncpy(settings.ntpServer1, loadedNtp1.c_str(), 63);
  settings.ntpServer1[63] = '\0';
  strncpy(settings.ntpServer2, loadedNtp2.c_str(), 63);
  settings.ntpServer2[63] = '\0';

  preferences.end();

  if (brightnessSettingsSanitized) {
    saveSettings();
    Serial.println("Brightness settings sanitized for this hardware build");
  }

  Serial.println("Settings loaded (v2.0 - Compact Grid Layout)");
}

// saveSettings() rewrites every key and blocks for ~220 ms.
void saveClockStyle() {
  preferences.begin("pcmonitor", false);
  preferences.putInt("clockStyle", settings.clockStyle);
  preferences.end();
}

void saveDisplayState() {
  preferences.begin("pcmonitor", false);
  preferences.putUChar("brightness", settings.displayBrightness);
  preferences.putBool("dispOn", settings.displayOn);
  preferences.end();
}

void saveLedState() {
  preferences.begin("pcmonitor", false);
  preferences.putBool("ledEnabled", settings.ledEnabled);
  preferences.putUChar("ledBright", settings.ledBrightness);
  preferences.end();
}

void saveSettings() {
  sanitizeBrightnessSettings();
  preferences.begin("pcmonitor", false); // Read-write
  preferences.putInt("clockStyle", settings.clockStyle);
  preferences.putString("cycleConfig", settings.cycleConfig);
  preferences.putInt("gmtOffset", settings.gmtOffset); // Keep for backward compatibility
  preferences.putBool("dst", settings.daylightSaving);  // Keep for backward compatibility
  preferences.putString("tz", settings.timezoneString); // New timezone string
  preferences.putUChar("tzIdx", settings.timezoneIndex); // Timezone region index
  preferences.putBool("use24Hour", settings.use24Hour);
  preferences.putInt("dateFormat", settings.dateFormat);
  preferences.putUChar("colonBlink", settings.colonBlinkMode);
  preferences.putUChar("colonRate", settings.colonBlinkRate);
  preferences.putUChar("refreshMode", settings.refreshRateMode);
  preferences.putUChar("refreshHz", settings.refreshRateHz);
  preferences.putBool("boostAnim", settings.boostAnimationRefresh);
  preferences.putUChar("brightness", settings.displayBrightness);
  preferences.putUChar("dimBright", settings.dimBrightness);
#if LED_PWM_ENABLED
  preferences.putBool("ledEnabled", settings.ledEnabled);
  preferences.putUChar("ledBright", settings.ledBrightness);
#endif
#if TOUCH_BUTTON_ENABLED
  preferences.putUChar("touchPin", settings.touchButtonPin);
#endif
  preferences.putUChar("marioBnceH", settings.marioBounceHeight);
  preferences.putUChar("marioBnceS", settings.marioBounceSpeed);
  preferences.putBool("marioSmooth", settings.marioSmoothAnimation);
  preferences.putUChar("marioWalkSpd", settings.marioWalkSpeed);
  preferences.putBool("marioEnctr", settings.marioIdleEncounters);
  preferences.putUChar("marioEncFrq", settings.marioEncounterFreq);
  preferences.putUChar("marioEncSpd", settings.marioEncounterSpeed);
  preferences.putUChar("pongBallSpd", settings.pongBallSpeed);
  preferences.putUChar("pongBncStr", settings.pongBounceStrength);
  preferences.putUChar("pongBncDmp", settings.pongBounceDamping);
  preferences.putUChar("pongPadWid", settings.pongPaddleWidth);
  preferences.putBool("pongHorizBnc", settings.pongHorizontalBounce);
  preferences.putUChar("pacmanSpeed", settings.pacmanSpeed);
  preferences.putUChar("pacmanEatSpeed", settings.pacmanEatingSpeed);
  preferences.putUChar("pacmanMouthSpd", settings.pacmanMouthSpeed);
  preferences.putUChar("pacmanPellCount", settings.pacmanPelletCount);
  preferences.putBool("pacmanPellRand", settings.pacmanPelletRandomSpacing);
  preferences.putBool("pacmanBounce", settings.pacmanBounceEnabled);
  preferences.putUChar("spaceChar", settings.spaceCharacterType);
  preferences.putUChar("spacePatrol", settings.spacePatrolSpeed);
  preferences.putUChar("spaceAttack", settings.spaceAttackSpeed);
  preferences.putUChar("spaceLaser", settings.spaceLaserSpeed);
  preferences.putUChar("spaceExpGrv", settings.spaceExplosionGravity);
  preferences.putUChar("snakeSpeed", settings.snakeSpeed);
  preferences.putUChar("snakeLen", settings.snakeLength);
  preferences.putBool("snakeBorder", settings.snakeWallBorder);
  preferences.putBool("snakeDate", settings.snakeShowDate);
  preferences.putUChar("tetFallSpd", settings.tetrisFallSpeed);
  preferences.putUChar("tetBlockSty", settings.tetrisBlockStyle);
  preferences.putBool("tetIdleTmbl", settings.tetrisIdleTumble);
  preferences.putUChar("tetAnimSty", settings.tetrisAnimStyle);
  preferences.putBool("tetShowDate", settings.tetrisShowDate);
  preferences.putUChar("tetDatePos", settings.tetrisDatePosition);
  preferences.putUChar("tetDotSpd", settings.tetrisDotSpeed);
  preferences.putUChar("tetDotOrd", settings.tetrisDotOrder);
  preferences.putBool("tetBounce", settings.tetrisDigitBounce);
  preferences.putBool("tetSmooth", settings.tetrisSmoothGame);
  preferences.putUChar("astShipSpd", settings.asteroidsShipSpeed);
  preferences.putUChar("astRocks", settings.asteroidsRockCount);
  preferences.putUChar("astRockSpd", settings.asteroidsRockSpeed);
  preferences.putBool("astDate", settings.asteroidsShowDate);
  preferences.putBool("astTransp", settings.asteroidsTransparent);
  preferences.putUChar("tronBike", settings.tronBikeStyle);
  preferences.putBool("tronGrid", settings.tronShowGrid);
  preferences.putBool("tronBorder", settings.tronShowBorder);

  preferences.putUChar("dinoSpeed", settings.dinoSpeed);
  preferences.putUChar("dinoCactus", settings.dinoCactusFreq);
  preferences.putBool("dinoClouds", settings.dinoShowClouds);
  preferences.putBool("dinoDate", settings.dinoShowDate);
  preferences.putUChar("lifeSpeed", settings.lifeSpeed);
  preferences.putUChar("lifeDensity", settings.lifeDensity);
  preferences.putBool("lifeDate", settings.lifeShowDate);
  preferences.putBool("lifeSmall", settings.lifeSmallClock);
  preferences.putBool("lifeCells", settings.lifeSmallCells);
  preferences.putUChar("lifePos", settings.lifeClockPos);
  preferences.putBool("dbTricks", settings.dragonIdleTricks);
  preferences.putFloat("weatherLat", settings.weatherLat);
  preferences.putFloat("weatherLon", settings.weatherLon);
  preferences.putBool("weatherF", settings.weatherUseFahrenheit);
  preferences.putUChar("weatherLay", settings.weatherLayout);
  preferences.putString("haHost", settings.ha.host);
  preferences.putUShort("haPort", settings.ha.port);
  preferences.putString("haToken", settings.ha.token);
  preferences.putString("haTemp", settings.ha.tempEntity);
  preferences.putString("haHum", settings.ha.humEntity);
  preferences.putString("haPrinter", settings.ha.printerEntity);
  preferences.putString("haMedia", settings.ha.mediaEntity);
  preferences.putString("haLights", settings.ha.lightEntities);
  preferences.putString("mqttHost", settings.mqtt.host);
  preferences.putUShort("mqttPort", settings.mqtt.port);
  preferences.putString("mqttUser", settings.mqtt.user);
  preferences.putString("mqttPass", settings.mqtt.password);
  preferences.putBool("dispOn", settings.displayOn);
  preferences.putUInt("readings", settings.readingStyles);
  preferences.putBool("printerAuto", settings.printerAuto);
  preferences.putBool("mediaAuto", settings.mediaAuto);
  preferences.putBool("buttonStyles", settings.buttonStyles);
  preferences.putUShort("screenHold", settings.screenHold);
  preferences.putBool("updAuto", settings.updateAuto);
  preferences.putBool("nightOn", settings.nightEnabled);
  preferences.putUShort("nightStart", settings.nightStart);
  preferences.putUShort("nightEnd", settings.nightEnd);

  // Save network configuration
  preferences.putString("deviceName", settings.deviceName);
  preferences.putBool("showIPBoot", settings.showIPAtBoot);
  preferences.putBool("useStaticIP", settings.useStaticIP);
  preferences.putString("staticIP", settings.staticIP);
  preferences.putString("gateway", settings.gateway);
  preferences.putString("subnet", settings.subnet);
  preferences.putString("dns1", settings.dns1);
  preferences.putString("dns2", settings.dns2);
  preferences.putString("ntpServer1", settings.ntpServer1);
  preferences.putString("ntpServer2", settings.ntpServer2);

  preferences.end();

  Serial.println("Settings saved (v2.0)!");
}
