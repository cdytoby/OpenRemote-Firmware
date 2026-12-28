#pragma once

#include <Arduino.h>

#include "power/battery_statistics.h"

String signedBatteryValue(float value, const char *suffix);
const char *batteryEstimateLabel(const BatteryMetrics &metrics);
String batteryLearnedAverageText(const BatteryMetrics &metrics);
String batteryEstimateText(const BatteryMetrics &metrics);
String batterySinceFullText(const BatteryMetrics &metrics);
void formatBatteryWidgetStatistic(uint8_t stat, char *valueOut, size_t valueSize,
                                  char *labelOut, size_t labelSize);
