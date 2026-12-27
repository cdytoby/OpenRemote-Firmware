#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "model/activity.h"

void appendRuntimeSequenceStep(ActivityStep *steps, uint8_t &stepCount,
                               uint32_t *deviceMask, JsonObjectConst step,
                               JsonDocument &doc, uint8_t depth = 0);
