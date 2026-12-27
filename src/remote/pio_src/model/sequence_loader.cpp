#include "model/sequence_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "model/activity.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_storage.h"
#include "model/tile.h"

void appendRuntimeSequenceStep(ActivityStep *steps, uint8_t &stepCount,
                               uint32_t *deviceMask, JsonObjectConst step,
                               JsonDocument &doc, uint8_t depth) {
  if (stepCount >= MAX_ACTIVITY_STEPS || depth > 3) return;
  const char *type = step["type"] | "";
  if (strcmp(type, "command") == 0) {
    Device *device = findRuntimeDevice(step["deviceId"] | "");
    DeviceCommand *command = findRuntimeCommand(device, step["commandId"] | "");
    if (!device || !command) return;
    ActivityStep &runtimeStep = steps[stepCount++];
    runtimeStep.kind = ActivityStep::COMMAND;
    runtimeStep.deviceIndex = (uint8_t)(device - devices);
    runtimeStep.commandIndex = (uint8_t)(command - device->commands);
    runtimeStep.delayMs = 0;
    runtimeStep.delayWhenDevicePoweredOn = false;
    if (deviceMask) {
      *deviceMask |= (1UL << runtimeStep.deviceIndex);
    }
    return;
  }
  if (strcmp(type, "delay") == 0) {
    ActivityStep &runtimeStep = steps[stepCount++];
    runtimeStep.kind = ActivityStep::DELAY;
    const char *condition = step["condition"] | "always";
    Device *conditionDevice = strcmp(condition, "device-powered-on") == 0
      ? findRuntimeDevice(step["conditionDeviceId"] | "") : nullptr;
    runtimeStep.deviceIndex = conditionDevice
      ? (uint8_t)(conditionDevice - devices) : 0xFF;
    runtimeStep.commandIndex = 0xFF;
    runtimeStep.delayMs = constrain((int)(step["ms"] | 250), 0, 120000);
    runtimeStep.delayWhenDevicePoweredOn = conditionDevice != nullptr;
    return;
  }
  if (strcmp(type, "macro") != 0) return;

  const char *macroId = step["macroId"] | "";
  for (JsonObjectConst macro : doc["macros"].as<JsonArrayConst>()) {
    if (strcmp(macro["id"] | "", macroId) != 0) continue;
    for (JsonObjectConst macroStep : macro["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(steps, stepCount, deviceMask, macroStep, doc,
                                depth + 1);
      if (stepCount >= MAX_ACTIVITY_STEPS) break;
    }
    break;
  }
}
