#pragma once

#include <Arduino.h>

#include "model/device.h"

enum RuntimePowerRole : uint8_t {
  RUNTIME_POWER_NONE,
  RUNTIME_POWER_ON,
  RUNTIME_POWER_OFF,
  RUNTIME_POWER_TOGGLE
};

enum RuntimeCommandResult : uint8_t {
  RUNTIME_COMMAND_FAILED,
  RUNTIME_COMMAND_SENT,
  RUNTIME_COMMAND_SKIPPED
};

bool locateRuntimeCommand(DeviceCommand *command, uint8_t &deviceIndex,
                          uint8_t &commandIndex);
RuntimePowerRole runtimePowerRole(const Device &device, uint8_t commandIndex);
int8_t activityPowerTarget(const Device &device, uint8_t commandIndex);
RuntimeCommandResult transmitRuntimeCommand(DeviceCommand *command,
                                            int8_t desiredPower = -1);
bool transmitIrCommand(const DeviceCommand &command);
