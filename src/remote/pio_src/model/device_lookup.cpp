#include "model/device_lookup.h"

#include <Arduino.h>

#include "model/device.h"
#include "model/runtime_storage.h"

Device *findRuntimeDevice(const char *id) {
  if (!id || !id[0]) return nullptr;
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if (strcmp(devices[i].id, id) == 0) return &devices[i];
  }
  return nullptr;
}

DeviceCommand *findRuntimeCommand(Device *device, const char *id) {
  if (!device || !id || !id[0]) return nullptr;
  for (uint8_t i = 0; i < device->commandCount; i++) {
    if (strcmp(device->commands[i].id, id) == 0) return &device->commands[i];
  }
  return nullptr;
}

static int16_t findPowerCommandIndex(Device &device, const char *const *names,
                                     size_t nameCount) {
  for (size_t nameIndex = 0; nameIndex < nameCount; nameIndex++) {
    for (uint8_t i = 0; i < device.commandCount; i++) {
      String label(device.commands[i].label);
      label.trim();
      if (label.equalsIgnoreCase(names[nameIndex])) return i;
    }
  }
  return -1;
}

int16_t inferPowerOnCommandIndex(Device &device) {
  static const char *explicitOnNames[] = {
    "power on", "turn on", "on"
  };
  int16_t found = findPowerCommandIndex(device, explicitOnNames,
    sizeof(explicitOnNames) / sizeof(explicitOnNames[0]));
  if (found >= 0) return found;
  static const char *toggleNames[] = {
    "power", "power toggle", "power on/off", "on/off"
  };
  return findPowerCommandIndex(device, toggleNames,
    sizeof(toggleNames) / sizeof(toggleNames[0]));
}

int16_t inferPowerOffCommandIndex(Device &device) {
  static const char *explicitOffNames[] = {
    "power off", "turn off", "standby", "off"
  };
  int16_t found = findPowerCommandIndex(device, explicitOffNames,
    sizeof(explicitOffNames) / sizeof(explicitOffNames[0]));
  if (found >= 0) return found;
  static const char *toggleNames[] = {
    "power", "power toggle", "power on/off", "on/off"
  };
  return findPowerCommandIndex(device, toggleNames,
    sizeof(toggleNames) / sizeof(toggleNames[0]));
}
