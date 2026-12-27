#pragma once

#include <Arduino.h>
#include <lvgl.h>

void registerSettingsBatteryCard(lv_obj_t *card, lv_obj_t *percent, lv_obj_t *fill,
                                 lv_obj_t *chip, lv_obj_t *chipLabel, bool stormy,
                                 float percentValue);
void serviceSettingsBatteryCard(unsigned long now, bool force = false);
void makeOmoteBatteryCard(int y);
