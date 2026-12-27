#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

bool embedSdFilesAsBase64(JsonArray target, const String &directory);
size_t embeddedFilesBytes(JsonArrayConst files);
bool restoreEmbeddedFiles(JsonArrayConst files, String &error,
                          float bandLow, float bandHigh);
