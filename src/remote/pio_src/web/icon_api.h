#pragma once

#include <Arduino.h>

extern String customIconUploadPath;
extern bool customIconUploadOk;

String iconDisplayName(String path);
void handleIconList();
void handleCustomIconUploadData();
void handleCustomIconDelete();
void handleCustomIconRename();
