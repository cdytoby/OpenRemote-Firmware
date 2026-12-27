#pragma once

#include <Arduino.h>

#include "widgets/power_widget.h"

uint8_t resolvedPowerRange(uint8_t kind, uint8_t custom);
void powerRangeChosenOnLcd(PowerWidgetUi *ui);
