#pragma once

#include <Arduino.h>

#include "model/device.h"

struct PowerMemoryEntry {
  char deviceId[48];
  bool on;
};

extern PowerMemoryEntry powerMemory[MAX_RUNTIME_DEVICES];
extern uint8_t powerMemoryCount;

bool rememberedDeviceOn(const Device &device);
bool rememberDevicePower(Device &device, bool on);
bool anyRememberedDeviceOn();
