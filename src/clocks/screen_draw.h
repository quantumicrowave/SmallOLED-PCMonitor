/*
 * SmallOLED-PCMonitor - Drawing helpers shared by the Home Assistant screens
 */

#ifndef SCREEN_DRAW_H
#define SCREEN_DRAW_H

#include <Arduino.h>
#include <time.h>

// A line that scrolls when it does not fit. Restarts when its text changes.
struct Marquee {
  uint32_t hash = 0;
  unsigned long since = 0;
};

void centredText(int cx, int y, const char* s, int size = 1);
void rightText(int right, int y, const char* s, int size = 1);

// Draws `s` from the left edge of the panel, `width` pixels wide
void drawMarquee(Marquee& m, int y, int width, const char* s, int size = 1);

// "HH:MM" as the user likes it, with the blinking colon when `blink`
void clockText(char* out, size_t size, const struct tm& t, bool blink);
// Small clock in the top right corner, and the line below the top row
void drawCornerClock();
void drawTopRule();

// Digits of the panel font, `size` times enlarged, with a narrow decimal point.
// Returns the x after the last column.
int bigNumberWidth(const char* s, int size);
int drawBigNumber(int x, int y, const char* s, int size);

// Progress as a row of blocks across the panel
void drawBlocks(int y, int h, float fraction);

void drawBar(int x, int y, int w, int h, float fraction);

#endif // SCREEN_DRAW_H
