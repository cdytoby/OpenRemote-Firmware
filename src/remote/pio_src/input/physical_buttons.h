#pragma once

#include <Arduino.h>

static const uint8_t PHYSICAL_BUTTON_COUNT = 24;

extern const char *PHYSICAL_BUTTON_NAMES[PHYSICAL_BUTTON_COUNT];

int8_t physicalButtonIndex(const char *name);
int8_t physicalButtonIndexForSwitch(uint8_t switchNumber);
