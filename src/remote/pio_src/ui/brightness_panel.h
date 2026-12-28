#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *brightnessOverlay;
extern lv_obj_t *brightnessPanel;
extern lv_obj_t *brightnessBatteryLabel;
extern lv_obj_t *brightnessBatteryUnderline;
extern unsigned long brightnessLastActivityMs;

void closeBrightnessPanel();
void toggleBrightnessPanel();
