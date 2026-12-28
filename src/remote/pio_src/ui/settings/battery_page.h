#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "power/battery_statistics.h"

extern lv_obj_t *batteryMetricNameLabels[8];
extern lv_obj_t *batteryMetricValueLabels[8];
extern unsigned long nextBatteryPageRefreshMs;

void updateBatteryMetricLabels(BatteryMetrics metrics);
void renderBatteryPage();
