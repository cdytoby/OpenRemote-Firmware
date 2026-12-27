#pragma once

#include <Arduino.h>

#include "model/activity.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/tile.h"

extern Device *devices;
extern Activity *activities;
extern Macro *macros;
extern Tile (*activityTiles)[MAX_ACTIVITY_TILES];
extern uint8_t *activityTileCounts;
extern uint8_t DEVICE_COUNT;
extern uint16_t devicesNotLoaded;
extern uint8_t ACTIVITY_COUNT;
extern uint8_t MACRO_COUNT;

void clearRuntimeCommands();
bool allocateRuntimeStorage();
char *duplicateRuntimeString(const String &value);
