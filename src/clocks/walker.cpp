/*
 * SmallOLED-PCMonitor - The Mario clock's character on other screens
 */

#include "walker.h"

#include "../config/config.h"
#include "clock_globals.h"
#include "clocks.h"

#define WALKER_COIN_STEPS 14

void walkerUpdate(Walker& w, float targetX, bool march) {
  unsigned long now = millis();
  // After a pause there is nothing to catch up on
  if (now - w.last > 500) w.last = now - MARIO_ANIM_SPEED;
  while (now - w.last >= MARIO_ANIM_SPEED) {
    w.last += MARIO_ANIM_SPEED;
    float speed = settings.marioWalkSpeed / 10.0f;
    float dx = targetX - w.x;
    bool moving = fabsf(dx) > speed;
    if (moving) {
      w.right = dx > 0;
      w.x += w.right ? speed : -speed;
    } else {
      w.x = targetX;
    }
    // On the spot the legs move at a quarter of the pace
    static uint8_t tick = 0;
    if (moving || (march && ++tick % 4 == 0)) w.frame = (w.frame + 1) % (settings.marioSmoothAnimation ? 4 : 2);
    if (w.airborne) {
      w.hop += w.hopSpeed;
      w.hopSpeed += GRAVITY;
      if (w.hop >= 0) {
        w.hop = 0;
        w.airborne = false;
      }
    }
    if (w.coinAge >= 0 && ++w.coinAge > WALKER_COIN_STEPS) w.coinAge = -1;
  }
}

void walkerHop(Walker& w, float power) {
  if (w.airborne) return;
  w.airborne = true;
  w.hop = 0;
  w.hopSpeed = -power;
}

void walkerCoin(Walker& w, int x, int top) {
  w.coinX = x;
  w.coinTop = top;
  w.coinAge = 0;
}

bool walkerAt(const Walker& w, float x) { return fabsf(w.x - x) < 0.5f; }

void walkerDraw(const Walker& w, int ground) {
  drawMario((int)roundf(w.x), ground + 1 + (int)w.hop, w.right, w.frame, w.airborne);
  if (w.coinAge >= 0) {
    // Up and back down again
    float t = w.coinAge / (float)WALKER_COIN_STEPS;
    drawCoinSprite(w.coinX, w.coinTop - (int)(20 * t * (1 - t)), w.coinAge);
  }
}
