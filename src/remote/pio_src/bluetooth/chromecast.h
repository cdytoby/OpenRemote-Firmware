#pragma once

#include <Arduino.h>

#include "model/device.h"

struct BluetoothPresetCommand {
  const char *id;
  const char *name;
  const char *report;
  uint16_t usage;
  const char *iconPath;
  // Every preset becomes a command on the Chromecast device, but only the
  // ones marked here are also placed as buttons on its page. The 26 letter
  // keys are assignable and stay off the page; 26 tiles nobody asked for
  // would be added to an existing device when it is paired.
  bool defaultTile;
};

bool configureBluetoothCommand(DeviceCommand &command, const char *label,
                               const char *reportName = nullptr, uint16_t usage = 0);
const BluetoothPresetCommand *findChromecastPresetCommand(const char *id,
                                                           const char *label);
// Adds the paired TV's device to the configuration if there is none. A device
// that exists only gets commands, tiles and button assignments it lacks if
// addMissing is set: otherwise they are missing because the user removed them.
bool ensureBluetoothRuntimeDevice(bool addMissing);
