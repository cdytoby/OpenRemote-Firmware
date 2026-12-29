#pragma once

#include <Arduino.h>

#include "model/tile.h"

const Tile *currentActivityTiles(uint8_t &count);
int8_t findRuntimeActivityIndex(const char *activityId);
// The activity marked in WebConfig to start with the remote, or -1.
int8_t findAutoStartActivity();
int8_t findRuntimeMacroIndex(const char *macroId);
