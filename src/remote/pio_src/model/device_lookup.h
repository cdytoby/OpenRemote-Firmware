#pragma once

#include <Arduino.h>

#include "model/device.h"

Device *findRuntimeDevice(const char *id);
DeviceCommand *findRuntimeCommand(Device *device, const char *id);
int16_t inferPowerOnCommandIndex(Device &device);
int16_t inferPowerOffCommandIndex(Device &device);
