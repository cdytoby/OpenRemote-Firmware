#pragma once

#include <Arduino.h>

bool jsonFileParsesCompletely(const String &path, String &reason);
bool htmlFileLooksComplete(const String &path);
