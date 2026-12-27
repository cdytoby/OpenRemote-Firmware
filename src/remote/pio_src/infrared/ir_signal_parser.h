#pragma once

#include <Arduino.h>

#include "model/device.h"

uint32_t parseFlipperHex(const char *text);
bool loadRawTimings(DeviceCommand &target, const char *text);
bool loadProntoTimings(DeviceCommand &target, const char *text);
