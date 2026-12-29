/*
 * SmallOLED-PCMonitor - Room temperature and humidity inside the clock styles
 *
 * Every clock style can show the readings of the Home Assistant room sensors,
 * each in its own way. This is what they share: the texts, and the row at the
 * top or bottom that the date and the readings take turns in.
 */

#ifndef ROOM_READING_H
#define ROOM_READING_H

#include <Arduino.h>
#include <time.h>

#define DEGREE "\xF7"      // in the panel font
#define ROW_CHARS 10       // of a date, and at most of the readings
#define ROW_SWAP_MS 8000   // a row that something in the game flips stays this long

struct RoomReading {
  float temp, humidity;
  char unit;       // 'C' or 'F'
  char tempText[6];   // "21.5" and a degree sign, empty without that sensor
  char humText[6];    // "45%", likewise
  char line[12];      // both with the unit, at most ROW_CHARS
};

// The current readings, if this clock style is set to show them. False also
// when Home Assistant has not answered for a while: the clock then looks as it
// does without them.
bool roomReading(uint8_t style, RoomReading& r);

// r.line with both values at a fraction of what they are, equally wide
void countedLine(const RoomReading& r, float fraction, char out[12]);

// Centred, in the small font
void drawRow(const char* s, int y);

// With the date and the readings in one row: true while it is the turn of the
// readings. Changes at :26 and :56, along with the minute change animations.
bool readingsTurn(const struct tm& t);

// A row that goes from one text to the next with an effect
struct RowChange {
  char shown[12] = "";
  char next[12] = "";
  unsigned long since = 0;
  bool running = false;
};

// Blinks away like a full line and is rebuilt from falling dots. To be drawn
// first: what is in the row already gets lost.
void drawRowFalling(RowChange& row, const char* s, int y);

// Drifts apart and gathers again. True on the frame it starts to.
bool drawRowScattering(RowChange& row, const char* s, int y);

#endif // ROOM_READING_H
