#pragma once

#include <Arduino.h>
#include <lvgl.h>

void styleModernSwitch(lv_obj_t *sw);
void styleModernSlider(lv_obj_t *sl, int knobPad = 6);
void styleOmoteSwitch(lv_obj_t *sw);
void styleOmoteSlider(lv_obj_t *sl, int knobPad = 6);
