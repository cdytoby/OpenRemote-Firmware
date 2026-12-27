#pragma once

#include <Arduino.h>

extern String themeUploadPath;
extern bool themeUploadOk;

void handleThemeStatusApi();
void handleThemeUploadData();
