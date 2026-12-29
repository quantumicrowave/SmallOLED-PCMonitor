/*
 * SmallOLED-PCMonitor - Common Clock Helpers
 *
 * Shared helper functions used by multiple clock implementations.
 */

#include "clocks.h"
#include "clock_globals.h"
#include "room_reading.h"
#include "../display/display.h"

static void advanceDisplayTimeState(int& hour, int& minute, bool& isPM) {
  minute++;
  if (minute < 60) {
    return;
  }

  minute = 0;

  if (settings.use24Hour) {
    hour = (hour + 1) % 24;
    return;
  }

  if (hour == 11) {
    hour = 12;
    isPM = !isPM;
  } else if (hour == 12) {
    hour = 1;
  } else {
    hour++;
  }
}

// ========== Colon Blink Helper ==========
bool shouldShowColon() {
  if (settings.colonBlinkMode == 0) {
    return true;  // Always on
  } else if (settings.colonBlinkMode == 2) {
    return false;  // Always off
  } else {
    // Blink mode - calculate blink state based on rate
    // colonBlinkRate is in tenths of Hz (10 = 1Hz, 20 = 2Hz, 5 = 0.5Hz)
    float hz = settings.colonBlinkRate / 10.0;
    unsigned long period_ms = (unsigned long)(1000.0 / hz);
    return (millis() % period_ms) < (period_ms / 2);  // 50% duty cycle
  }
}

// ========== Time Formatting Helpers ==========
void formatTimeForDisplay(int hour24, int minute, int& displayHour,
                          int& displayMin, bool& isPM) {
  displayHour = hour24;
  displayMin = minute;
  isPM = hour24 >= 12;

  if (!settings.use24Hour) {
    displayHour = hour24 % 12;
    if (displayHour == 0) {
      displayHour = 12;
    }
  }
}

void syncDisplayedTime(const struct tm* timeinfo) {
  formatTimeForDisplay(timeinfo->tm_hour, timeinfo->tm_min, displayed_hour,
                       displayed_min, displayed_is_pm);
}

void advanceDisplayedTimeOneMinute() {
  advanceDisplayTimeState(displayed_hour, displayed_min, displayed_is_pm);
}

bool displayedTimeMatches(const struct tm* timeinfo) {
  int realHour = 0;
  int realMin = 0;
  bool realIsPM = false;
  formatTimeForDisplay(timeinfo->tm_hour, timeinfo->tm_min, realHour, realMin,
                       realIsPM);
  return displayed_hour == realHour && displayed_min == realMin &&
         displayed_is_pm == realIsPM;
}

uint8_t getDisplayedDigitValue(uint8_t digitIndex) {
  switch (digitIndex) {
    case 0:
      return displayed_hour / 10;
    case 1:
      return displayed_hour % 10;
    case 3:
      return displayed_min / 10;
    case 4:
      return displayed_min % 10;
    default:
      return 0;
  }
}

void updateDisplayedTimeDigit(uint8_t digitIndex, uint8_t newValue) {
  int oldHour = displayed_hour;

  int hourTens = displayed_hour / 10;
  int hourOnes = displayed_hour % 10;
  int minTens = displayed_min / 10;
  int minOnes = displayed_min % 10;

  if (digitIndex == 0) {
    hourTens = newValue;
    displayed_hour = hourTens * 10 + hourOnes;
  } else if (digitIndex == 1) {
    hourOnes = newValue;
    displayed_hour = hourTens * 10 + hourOnes;
  } else if (digitIndex == 3) {
    minTens = newValue;
    displayed_min = minTens * 10 + minOnes;
  } else if (digitIndex == 4) {
    minOnes = newValue;
    displayed_min = minTens * 10 + minOnes;
  }

  if (!settings.use24Hour && oldHour == 11 && displayed_hour == 12) {
    displayed_is_pm = !displayed_is_pm;
  }

  if (!time_overridden) {
    time_override_start = millis();
  }
  time_overridden = true;
}

// Centralized time-override maintenance. Called once per frame from each
// animated clock's display function. Clears the override either after
// TIME_OVERRIDE_MAX_MS (absolute cap from the start of the override) or
// when the caller is animation-idle and the cached time matches NTP.
// Force-syncs displayed time on timeout-driven clears so a stuck animation
// can never leave displayed_hour/displayed_min behind reality.
void maintainTimeOverride(const struct tm* timeinfo, bool animationIdle) {
  if (!time_overridden) {
    return;
  }
  bool ntp_matches = animationIdle && displayedTimeMatches(timeinfo);
  bool timeout_expired = (millis() - time_override_start > TIME_OVERRIDE_MAX_MS);
  if (ntp_matches || timeout_expired) {
    time_overridden = false;
    if (timeout_expired && !ntp_matches) {
      syncDisplayedTime(timeinfo);
    }
  }
}

void formatDate(char* out, size_t len, const struct tm& t) {
  int d = t.tm_mday, m = t.tm_mon + 1, y = t.tm_year + 1900;
  switch (settings.dateFormat) {
    case 1:  snprintf(out, len, "%02d/%02d/%04d", m, d, y); break;
    case 2:  snprintf(out, len, "%04d-%02d-%02d", y, m, d); break;
    case 3:  snprintf(out, len, "%02d.%02d.%04d", d, m, y); break;
    default: snprintf(out, len, "%02d/%02d/%04d", d, m, y); break;
  }
}

void drawMeridiemIndicator(int x, int y, bool isPM) {
  if (settings.use24Hour) {
    return;
  }

  display.setTextSize(1);
  display.setCursor(x, y);
  display.print(isPM ? "PM" : "AM");
}

// ========== Digit Bounce Animation ==========
void triggerDigitBounce(int digitIndex) {
  if (digitIndex >= 0 && digitIndex < 5) {
    // Use user-configured bounce height (stored as tenths, convert to float, negate for upward velocity)
    digit_velocity[digitIndex] = -(settings.marioBounceHeight / 10.0);
  }
}

// Gravity-based bounce for Mario clock (delta-time independent physics)
void updateDigitBounce() {
  static unsigned long lastPhysicsUpdate = 0;
  unsigned long currentTime = millis();

  // Calculate delta time in seconds (time since last physics update)
  float deltaTime = (currentTime - lastPhysicsUpdate) / 1000.0;

  // Cap delta time to prevent huge jumps on first call or after long pauses
  if (deltaTime > 0.1 || lastPhysicsUpdate == 0) {
    deltaTime = 0.025;  // Default to 25ms (40 Hz) for first frame
  }

  lastPhysicsUpdate = currentTime;

  // Target physics rate: 50ms (20 FPS) for consistent behavior
  // Scale physics to match original 50ms timing
  float physicsScale = deltaTime / 0.05;  // Normalize to 50ms reference frame

  for (int i = 0; i < 5; i++) {
    if (digit_offset_y[i] != 0 || digit_velocity[i] != 0) {
      // Use user-configured fall speed (stored as tenths, convert to float)
      // Scale by physicsScale to maintain consistent speed regardless of refresh rate
      digit_velocity[i] += (settings.marioBounceSpeed / 10.0) * physicsScale;
      digit_offset_y[i] += digit_velocity[i] * physicsScale;

      if (digit_offset_y[i] >= 0) {
        digit_offset_y[i] = 0;
        digit_velocity[i] = 0;
      }
    }
  }
}

// ========== Calculate Target Digits for Minute Change ==========
void calculateTargetDigits(int current_hour, int current_min, bool current_is_pm) {
  int next_hour = current_hour;
  int next_min = current_min;
  bool next_is_pm = current_is_pm;
  advanceDisplayTimeState(next_hour, next_min, next_is_pm);

  // Compare digits and build target list
  num_targets = 0;

  // Hour tens (position 0) - add +7 to center Mario/Space on digit
  if ((current_hour / 10) != (next_hour / 10)) {
    target_x_positions[num_targets] = DIGIT_X[0] + 7;
    target_digit_index[num_targets] = 0;
    target_digit_values[num_targets] = next_hour / 10;
    num_targets++;
  }

  // Hour ones (position 1) - add +7 to center Mario/Space on digit
  if ((current_hour % 10) != (next_hour % 10)) {
    target_x_positions[num_targets] = DIGIT_X[1] + 7;
    target_digit_index[num_targets] = 1;
    target_digit_values[num_targets] = next_hour % 10;
    num_targets++;
  }

  // Minute tens (position 3 - skip colon at 2) - add +7 to center Mario/Space on digit
  if ((current_min / 10) != (next_min / 10)) {
    target_x_positions[num_targets] = DIGIT_X[3] + 7;
    target_digit_index[num_targets] = 3;
    target_digit_values[num_targets] = next_min / 10;
    num_targets++;
  }

  // Minute ones (position 4) - add +7 to center Mario/Space on digit
  if ((current_min % 10) != (next_min % 10)) {
    target_x_positions[num_targets] = DIGIT_X[4] + 7;
    target_digit_index[num_targets] = 4;
    target_digit_values[num_targets] = next_min % 10;
    num_targets++;
  }
}

// Thermometer and temperature, droplet and humidity
static void drawRoomLine(const RoomReading& room, int y) {
  static const uint8_t THERMOMETER[] = {0x70, 0x50, 0x50, 0x70, 0xF8, 0xF8, 0x70};
  static const uint8_t DROPLET[] = {0x20, 0x20, 0x70, 0x70, 0xF8, 0xE8, 0x70};
  const int icon = 9, gap = 18;
  char temp[8] = "";
  if (room.tempText[0]) snprintf(temp, sizeof(temp), "%s%c", room.tempText, room.unit);
  int tw = temp[0] ? icon + (int)strlen(temp) * 6 : 0;
  int hw = room.humText[0] ? icon + (int)strlen(room.humText) * 6 : 0;
  int x = (SCREEN_WIDTH - tw - hw - (tw && hw ? gap : 0)) / 2;
  display.setTextSize(1);
  if (tw) {
    display.drawBitmap(x, y, THERMOMETER, 5, 7, DISPLAY_WHITE);
    display.setCursor(x + icon, y);
    display.print(temp);
    x += tw + gap;
  }
  if (hw) {
    display.drawBitmap(x, y, DROPLET, 5, 7, DISPLAY_WHITE);
    display.setCursor(x + icon, y);
    display.print(room.humText);
  }
}

// ========== Standard Clock Display ==========
void displayStandardClock() {
  struct tm timeinfo;
  if(!getTimeWithTimeout(&timeinfo)) {
    display.setTextSize(1);
    display.setCursor(20, 28);
    if (!ntpSynced) {
      display.print("Syncing time...");
    } else {
      display.print("Time Error");
    }
    return;
  }

  // Time display
  display.setTextSize(3);
  char timeStr[9];

  int displayHour = 0;
  int displayMin = 0;
  bool isPM = false;
  formatTimeForDisplay(timeinfo.tm_hour, timeinfo.tm_min, displayHour,
                       displayMin, isPM);

  // Use blinking colon based on settings
  char separator = shouldShowColon() ? ':' : ' ';
  sprintf(timeStr, "%02d%c%02d", displayHour, separator, displayMin);

  // Center time
  int time_width = 5 * 18;  // 5 chars * 18px
  int time_x = (SCREEN_WIDTH - time_width) / 2;
  display.setCursor(time_x, 7);
  display.print(timeStr);

  // AM/PM indicator for 12-hour format
  drawMeridiemIndicator(110, 7, isPM);

  // Date and day of week. With the room readings on, the day moves up to the
  // date and leaves its line to them.
  char dateStr[12];
  formatDate(dateStr, sizeof(dateStr), timeinfo);
  const char* days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  const char* dayName = days[timeinfo.tm_wday];
  RoomReading room;
  if (roomReading(1, room)) {
    char line[24];
    snprintf(line, sizeof(line), "%.3s %s", dayName, dateStr);
    drawRow(line, 37);
    drawRoomLine(room, 51);
  } else {
    drawRow(dateStr, 37);
    drawRow(dayName, 51);
  }

  // Draw no-WiFi icon if disconnected
  if (!wifiConnected) {
    drawNoWiFiIcon(0, 0);
  }
}

// ========== Large Clock Display ==========
void displayLargeClock() {
  struct tm timeinfo;
  if(!getTimeWithTimeout(&timeinfo)) {
    display.setTextSize(1);
    display.setCursor(20, 28);
    if (!ntpSynced) {
      display.print("Syncing time...");
    } else {
      display.print("Time Error");
    }
    return;
  }

  int displayHour = 0;
  int displayMin = 0;
  bool isPM = false;
  formatTimeForDisplay(timeinfo.tm_hour, timeinfo.tm_min, displayHour,
                       displayMin, isPM);

  RoomReading room;
  bool reading = roomReading(2, room);

  // Large time display - size 4 (24px per char)
  display.setTextSize(4);
  char timeStr[6];
  // Use blinking colon based on settings
  char separator = shouldShowColon() ? ':' : ' ';
  sprintf(timeStr, "%02d%c%02d", displayHour, separator, displayMin);

  // Center time: 5 chars * 24px = 120px, centered in 128px
  int time_x = (SCREEN_WIDTH - 120) / 2;
  display.setCursor(time_x, reading ? 2 : 4);
  display.print(timeStr);

  // AM/PM indicator for 12-hour format lives in the bottom-right corner here,
  // so it does not collide with the oversized minute digits.
  drawMeridiemIndicator(110, reading ? 55 : 54, isPM);

  // Date at bottom, below the room readings if those are on
  char dateStr[12];
  formatDate(dateStr, sizeof(dateStr), timeinfo);
  drawRow(dateStr, reading ? 55 : 54);
  if (reading) {
    // Centred as one line. The gap gives way when both are at their widest.
    int w = (int)strlen(room.tempText) * 12, h = (int)strlen(room.humText) * 12;
    int gap = w && h ? min(16, SCREEN_WIDTH + 2 - w - h) : 0;
    int x = (SCREEN_WIDTH + 2 - w - h - gap) / 2;
    display.setTextSize(2);
    display.setTextWrap(false);
    display.setCursor(x, 36);
    display.print(room.tempText);
    display.setCursor(x + w + gap, 36);
    display.print(room.humText);
    display.setTextWrap(true);
  }

  // Draw no-WiFi icon if disconnected
  if (!wifiConnected) {
    drawNoWiFiIcon(0, 0);
  }
}
