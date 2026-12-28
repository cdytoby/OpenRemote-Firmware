#pragma once

#include <Arduino.h>

static const char *const DEVICE_INDEX_PATH = "/devices/index.txt";

uint16_t countSavedIrDeviceFiles();
void rememberSavedIrDeviceFile(const String &path);
void forgetSavedIrDeviceFile(const String &path);
