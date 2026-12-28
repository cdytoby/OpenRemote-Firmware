#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

static const char *const RUNTIME_CONFIG_PATH = "/config/runtime.json";
static const char *const RUNTIME_CONFIG_UPLOAD_PATH = "/tmp/runtime.upload.json";
static const char *const RUNTIME_CONFIG_BACKUP_PATH = "/config/runtime.previous.json";

extern volatile bool pendingRuntimeReload;
extern volatile bool runtimeReloadCanRollback;
extern volatile unsigned long runtimeReloadAfterMs;

bool loadRuntimeConfig();
bool saveRuntimeConfigDocument(JsonDocument &doc, String &error);
