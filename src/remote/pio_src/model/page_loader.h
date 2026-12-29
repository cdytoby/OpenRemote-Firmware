#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

void loadActivitiesPage(JsonArrayConst configuredPages);
void loadExtraDeviceCommands(JsonArrayConst configuredPages);
void loadDevicePages(JsonArrayConst configuredPages, bool *smartBindingsApplied);
