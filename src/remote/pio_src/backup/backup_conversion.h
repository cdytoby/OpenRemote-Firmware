#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

void rebuildRuntimeDerivedPages(JsonDocument &runtime,
                                const char *settingsTheme,
                                const char *activitiesTheme);
bool convertWebBackupToRuntime(JsonDocument &backup, String &error);
