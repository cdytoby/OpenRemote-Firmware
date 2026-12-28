#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_instance.h"

void buildWidgetBatteryFace(WidgetInstance &instance, lv_obj_t *parent,
                            int width, int height, bool expanded,
                            uint8_t batteryStatistic);
uint8_t resolvedBatteryStatistic(uint8_t kind, uint8_t custom);
