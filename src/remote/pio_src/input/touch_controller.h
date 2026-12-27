#pragma once

#include <Arduino.h>

enum TouchSampleStatus : int8_t {
  TOUCH_SAMPLE_INVALID = -1,
  TOUCH_SAMPLE_RELEASED = 0,
  TOUCH_SAMPLE_PRESSED = 1
};

extern bool touchFound;

TouchSampleStatus readTouchSample(uint16_t &x, uint16_t &y);
bool readTouch(uint16_t &x, uint16_t &y);
void sleepTouchController();
void wakeTouchController(uint32_t settleMs = 80);
