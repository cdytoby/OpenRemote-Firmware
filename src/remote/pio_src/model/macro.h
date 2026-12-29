#pragma once

#include <Arduino.h>

#include "model/activity.h"

static const uint8_t MAX_RUNTIME_MACROS = 48;

struct Macro {
  char id[48];
  char name[32];
  ActivityStep steps[MAX_ACTIVITY_STEPS];
  uint8_t stepCount;
};
