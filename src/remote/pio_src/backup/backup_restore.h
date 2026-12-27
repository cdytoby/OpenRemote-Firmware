#pragma once

#include <Arduino.h>

bool backupCategoryIsRestorable(const char *category);
bool restoreLcdFullBackup(const char *name, String &error, bool reloadNow = true);
