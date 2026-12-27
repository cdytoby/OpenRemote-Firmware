#pragma once

#include <Arduino.h>
#include <lvgl.h>

struct ScrollSafeSliderState {
  int32_t committedValue;
  lv_point_t startPoint;
  lv_point_t lastPoint;
  bool tracking;
  bool horizontal;
  bool vertical;
  bool restoring;
};

static const uint8_t MAX_SCROLL_SAFE_SLIDERS = 10;

extern ScrollSafeSliderState scrollSafeSliderStates[MAX_SCROLL_SAFE_SLIDERS];
extern uint8_t scrollSafeSliderCount;

void attachScrollSafeSlider(lv_obj_t *slider, int32_t initialValue);
