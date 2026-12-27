#pragma once

#include <Arduino.h>

void deleteSdTree(const String &path);
bool copySdFile(const String &sourcePath, const String &destinationPath);
