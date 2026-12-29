#include "model/activity_lookup.h"

#include <Arduino.h>

#include "model/runtime_storage.h"
#include "model/tile.h"
#include "ui/navigation.h"

const Tile *currentActivityTiles(uint8_t &count) {
  if (activeActivity < 0 || activeActivity >= ACTIVITY_COUNT) {
    count = 0;
    return activityTiles[0];
  }
  count = activityTileCounts[activeActivity];
  return activityTiles[activeActivity];
}

int8_t findRuntimeActivityIndex(const char *activityId) {
  if (!activityId || !activityId[0]) return -1;
  for (uint8_t index = 0; index < ACTIVITY_COUNT; index++) {
    if (strcmp(activities[index].id, activityId) == 0) return (int8_t)index;
  }
  return -1;
}

int8_t findAutoStartActivity() {
  for (uint8_t index = 0; index < ACTIVITY_COUNT; index++) {
    if (activities[index].autoStart) return (int8_t)index;
  }
  return -1;
}

int8_t findRuntimeMacroIndex(const char *macroId) {
  if (!macroId || !macroId[0]) return -1;
  for (uint8_t index = 0; index < MACRO_COUNT; index++) {
    if (strcmp(macros[index].id, macroId) == 0) return (int8_t)index;
  }
  return -1;
}
