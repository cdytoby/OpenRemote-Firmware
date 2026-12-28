#pragma once

#include <Arduino.h>
#include <lvgl.h>

static const uint8_t TOUCH_TRAIL_POINT_COUNT = 8;

struct TouchTrailPoint {
  lv_obj_t *dot;
  unsigned long createdMs;
  bool active;
};

extern lv_obj_t *touchDiagnosticLabel;
extern lv_obj_t *touchDot;
extern lv_obj_t *touchReticleTicks[4];
extern TouchTrailPoint touchTrail[TOUCH_TRAIL_POINT_COUNT];
extern unsigned long lastTouchDiagnosticLogMs;
extern unsigned long touchDiagnosticHoldUntilMs;

void showLiveTouchDiagnostic(uint16_t x, uint16_t y, unsigned long now);
void holdReleasedTouchDiagnostic(uint16_t x, uint16_t y, unsigned long now);
