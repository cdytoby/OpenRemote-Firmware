#pragma once

#include <Arduino.h>

extern String widgetWallpaperUploadPath;
extern bool widgetWallpaperUploadOk;

void handleWidgetWallpaperUploadData();
void handleWidgetWallpaperDelete();
