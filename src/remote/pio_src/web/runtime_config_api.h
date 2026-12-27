#pragma once

#include <Arduino.h>

bool runtimeConfigFileLooksValid(const char *path, String &errorText);
bool commitRuntimeConfigTemp(String &errorText);
void scheduleRuntimeReloadAfterSync();
void handleRuntimeConfigUploadData();
void handleRuntimeConfigUpload();
void handleRuntimeConfigDownload();
