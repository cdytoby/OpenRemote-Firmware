#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern bool pageTransitionSwitching;
extern bool pageTransitionActive;

void createPageTransitionLayer(lv_obj_t *parent);
void startPageTransition(uint8_t target);
