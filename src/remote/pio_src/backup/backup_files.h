#pragma once

#include <Arduino.h>

bool isBackupExcludedPath(const String &path);
bool copySdTree(const String &sourcePath, const String &destinationPath);
uint16_t countSdFiles(const String &path);
