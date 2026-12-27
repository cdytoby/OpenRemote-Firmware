#pragma once

#include <Arduino.h>

#include "model/device.h"

Device *findRuntimeDevice(const char *id);
DeviceCommand *findRuntimeCommand(Device *device, const char *id);
int8_t inferPowerOnCommandIndex(Device &device);
int8_t inferPowerOffCommandIndex(Device &device);
