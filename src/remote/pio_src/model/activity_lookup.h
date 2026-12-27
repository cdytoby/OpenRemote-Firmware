#pragma once

#include <Arduino.h>

#include "model/tile.h"

const Tile *currentActivityTiles(uint8_t &count);
int8_t findRuntimeActivityIndex(const char *activityId);
int8_t findRuntimeMacroIndex(const char *macroId);
