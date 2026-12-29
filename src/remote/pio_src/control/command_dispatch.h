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
  RUNTIME_COMMAND_SKIPPED,
  RUNTIME_COMMAND_BUSY   // another command is still being sent over Wi-Fi
};

bool locateRuntimeCommand(DeviceCommand *command, uint8_t &deviceIndex,
                          uint8_t &commandIndex);
RuntimePowerRole runtimePowerRole(const Device &device, uint8_t commandIndex);
bool isPowerMemoryCommand(const DeviceCommand &command);
// A command over Wi-Fi is only started; networkTicket tells when it is sent.
RuntimeCommandResult transmitRuntimeCommand(DeviceCommand *command, uint32_t *networkTicket = nullptr);
// Infrared and Bluetooth.
bool transmitIrCommand(const DeviceCommand &command);
