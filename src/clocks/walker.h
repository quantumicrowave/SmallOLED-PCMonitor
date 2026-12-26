/*
 * SmallOLED-PCMonitor - The Mario clock's character on other screens
 *
 * Walking, hopping and coins for the Home Assistant screens. The sprites are
 * the ones the Mario clock draws.
 */

#ifndef WALKER_H
#define WALKER_H

#include <Arduino.h>

struct Walker {
  float x = -12;
  float hop = 0;         // pixels above the ground, negative is up
  float hopSpeed = 0;
  bool airborne = false;
  bool right = true;
  uint8_t frame = 0;
  int16_t coinX = 0;
  int16_t coinTop = 0;   // where the coin started
  int8_t coinAge = -1;   // -1: no coin
  unsigned long last = 0;
};

// Advances to now. Walks towards `targetX` at the Mario clock's walking speed;
// `march` keeps the legs moving once there.
void walkerUpdate(Walker& w, float targetX, bool march);
void walkerHop(Walker& w, float power = 3.2f);
void walkerCoin(Walker& w, int x, int top);
bool walkerAt(const Walker& w, float x);

// `ground` is the first row of whatever it stands on
void walkerDraw(const Walker& w, int ground);

#endif // WALKER_H
