#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

bool readConfigFile(const char *path, JsonDocument &doc);
bool loadConfigFile(const char *path, JsonDocument &doc);
bool saveConfigFile(const char *path, JsonDocument &doc);
