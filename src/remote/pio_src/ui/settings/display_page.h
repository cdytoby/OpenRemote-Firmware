#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *stormyWakeDropdown;
extern lv_obj_t *displayValueLabels[7];

void renderDisplayPage();
