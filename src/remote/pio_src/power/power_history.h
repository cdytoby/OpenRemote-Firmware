#pragma once

#include <Arduino.h>

#include "widgets/power_widget.h"

PowerSeries firmwarePowerSeries();
void powerHistoryEvent(const char *event);
void servicePowerHistory(unsigned long now);
void servicePowerSeed();
