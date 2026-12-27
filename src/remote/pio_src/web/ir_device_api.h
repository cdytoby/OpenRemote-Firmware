#pragma once

#include <Arduino.h>

extern String deviceFileUploadPath;
extern bool deviceFileUploadOk;

void handleIrDeviceRenameApi();
void handleDeviceFileUploadData();
void handleFileBackedDeviceDelete();
