#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

void addRemoteRecordsToBackup(JsonDocument &backup);
bool restoreRemoteRecords(JsonDocument &backup, String &error);
