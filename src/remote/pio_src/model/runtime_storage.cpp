#include "model/runtime_storage.h"

#include <Arduino.h>

#include "control/activity_sequence.h"
#include "model/activity.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/tile.h"
#include "ui/page_ui.h"

// OpenRemote ships with no demonstration devices or activities. WebConfig
// writes the user's real model to /config/runtime.json on the SD card.
Device *devices = nullptr;
Activity *activities = nullptr;
Macro *macros = nullptr;
Tile (*activityTiles)[MAX_ACTIVITY_TILES] = nullptr;
uint8_t *activityTileCounts = nullptr;
uint8_t DEVICE_COUNT = 0;

// Devices left out because the remote was full; the Devices list says so.
uint16_t devicesNotLoaded = 0;
uint8_t ACTIVITY_COUNT = 0;
uint8_t MACRO_COUNT = 0;

void clearRuntimeCommands() {
  if (!devices || !activities || !macros || !activityTiles) return;
  for (uint8_t deviceIndex = 0; deviceIndex < MAX_RUNTIME_DEVICES; deviceIndex++) {
    for (uint8_t commandIndex = 0; commandIndex < DEVICE_COMMAND_CAPACITY; commandIndex++) {
      if (devices[deviceIndex].commands[commandIndex].rawTimings) {
        free(devices[deviceIndex].commands[commandIndex].rawTimings);
        devices[deviceIndex].commands[commandIndex].rawTimings = nullptr;
      }
      if (devices[deviceIndex].commands[commandIndex].iconPath) {
        free(devices[deviceIndex].commands[commandIndex].iconPath);
        devices[deviceIndex].commands[commandIndex].iconPath = nullptr;
      }
      char **mqttStrings[8] = {
        &devices[deviceIndex].commands[commandIndex].mqttTopic,
        &devices[deviceIndex].commands[commandIndex].mqttPayload,
        &devices[deviceIndex].commands[commandIndex].mqttStateTopic,
        &devices[deviceIndex].commands[commandIndex].mqttStateOnValue,
        &devices[deviceIndex].commands[commandIndex].haEntityId,
        &devices[deviceIndex].commands[commandIndex].haService,
        &devices[deviceIndex].commands[commandIndex].haDataKey,
        &devices[deviceIndex].commands[commandIndex].haStateOnValue
      };
      for (uint8_t s = 0; s < 8; s++) {
        if (*mqttStrings[s]) {
          free(*mqttStrings[s]);
          *mqttStrings[s] = nullptr;
        }
      }
    }
  }
  for (uint8_t activityIndex = 0; activityIndex < MAX_RUNTIME_ACTIVITIES; activityIndex++) {
    if (activities[activityIndex].iconPath) {
      free(activities[activityIndex].iconPath);
      activities[activityIndex].iconPath = nullptr;
    }
    for (uint8_t tileIndex = 0; tileIndex < MAX_ACTIVITY_TILES; tileIndex++) {
      if (activityTiles[activityIndex][tileIndex].iconPath) {
        free(activityTiles[activityIndex][tileIndex].iconPath);
        activityTiles[activityIndex][tileIndex].iconPath = nullptr;
      }
    }
  }
}

bool allocateRuntimeStorage() {
  if (devices && activities && macros && activityTiles && activityTileCounts &&
      queuedSteps) return true;
  if (!psramFound()) {
    Serial.println("Runtime storage: PSRAM unavailable; select OPI PSRAM in Arduino IDE");
    return false;
  }

  devices = static_cast<Device *>(ps_malloc(sizeof(Device) * MAX_RUNTIME_DEVICES));
  activities = static_cast<Activity *>(ps_malloc(sizeof(Activity) * MAX_RUNTIME_ACTIVITIES));
  macros = static_cast<Macro *>(ps_malloc(sizeof(Macro) * MAX_RUNTIME_MACROS));
  activityTiles = static_cast<Tile (*)[MAX_ACTIVITY_TILES]>(
    ps_malloc(sizeof(Tile) * MAX_RUNTIME_ACTIVITIES * MAX_ACTIVITY_TILES));
  activityTileCounts = static_cast<uint8_t *>(ps_malloc(MAX_RUNTIME_ACTIVITIES));
  queuedSteps = static_cast<ActivityStep *>(ps_malloc(sizeof(ActivityStep) * MAX_QUEUED_STEPS));
  // Each page slot's command bindings, moved out of internal RAM. Allocated
  // here so a failure is caught with the other runtime tables rather than
  // surfacing later as a null dereference while rendering.
  bool pageBindingsOk = true;
  for (uint8_t slot = 0; slot < PAGE_SLOT_COUNT; slot++) {
    pageUi[slot].commandBindings = static_cast<UiCommandBinding *>(
      ps_malloc(sizeof(UiCommandBinding) * MAX_DEVICE_COMMANDS));
    if (!pageUi[slot].commandBindings) pageBindingsOk = false;
    else memset(pageUi[slot].commandBindings, 0,
                sizeof(UiCommandBinding) * MAX_DEVICE_COMMANDS);
  }
  if (!devices || !activities || !macros || !activityTiles || !activityTileCounts ||
      !queuedSteps || !pageBindingsOk) {
    for (uint8_t slot = 0; slot < PAGE_SLOT_COUNT; slot++) {
      if (pageUi[slot].commandBindings) {
        free(pageUi[slot].commandBindings);
        pageUi[slot].commandBindings = nullptr;
      }
    }
    if (devices) free(devices);
    if (activities) free(activities);
    if (macros) free(macros);
    if (activityTiles) free(activityTiles);
    if (activityTileCounts) free(activityTileCounts);
    if (queuedSteps) free(queuedSteps);
    devices = nullptr;
    activities = nullptr;
    macros = nullptr;
    activityTiles = nullptr;
    activityTileCounts = nullptr;
    queuedSteps = nullptr;
    Serial.println("Runtime storage: PSRAM allocation failed");
    return false;
  }

  memset(devices, 0, sizeof(Device) * MAX_RUNTIME_DEVICES);
  memset(activities, 0, sizeof(Activity) * MAX_RUNTIME_ACTIVITIES);
  memset(macros, 0, sizeof(Macro) * MAX_RUNTIME_MACROS);
  memset(activityTiles, 0, sizeof(Tile) * MAX_RUNTIME_ACTIVITIES * MAX_ACTIVITY_TILES);
  memset(activityTileCounts, 0, MAX_RUNTIME_ACTIVITIES);
  Serial.printf("Runtime storage: %u bytes in PSRAM, %u bytes internal heap free\n",
                (unsigned)(sizeof(Device) * MAX_RUNTIME_DEVICES +
                           sizeof(Activity) * MAX_RUNTIME_ACTIVITIES +
                           sizeof(Macro) * MAX_RUNTIME_MACROS +
                           sizeof(Tile) * MAX_RUNTIME_ACTIVITIES * MAX_ACTIVITY_TILES +
                           MAX_RUNTIME_ACTIVITIES),
                (unsigned)ESP.getFreeHeap());
  return true;
}

char *duplicateRuntimeString(const String &value) {
  if (!value.length()) return nullptr;
  char *copy = static_cast<char *>(psramFound() ? ps_malloc(value.length() + 1) : malloc(value.length() + 1));
  if (!copy) return nullptr;
  memcpy(copy, value.c_str(), value.length() + 1);
  return copy;
}
