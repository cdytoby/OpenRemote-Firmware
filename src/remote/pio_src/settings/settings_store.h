#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// The remote's own settings. See "Settings on the SD card".
static const char *const SETTINGS_PATH = "/config/settings.json";
static const char *const CREDENTIALS_PATH = "/config/credentials.json";
static const char *const RUNTIME_EXPORT_PATH = "/tmp/runtime.export.json";

extern bool cardSettingsLoaded;

void loadCardSettings(JsonDocument &settings);
void mergeIncomingSettings(JsonDocument &settings, JsonObjectConst incoming);
bool saveSettingsToCard(JsonObjectConst incoming = JsonObjectConst());
void composeSettings(JsonDocument &runtime, bool withCredentials);
bool exportRuntimeConfig();
bool saveWidgetRanges();
