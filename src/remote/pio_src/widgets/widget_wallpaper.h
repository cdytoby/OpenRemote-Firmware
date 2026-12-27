#pragma once

#include <Arduino.h>

void clearWidgetWallpaperCache();
const char *widgetWallpaperPath(uint8_t kind, bool expanded);
const void *widgetWallpaperSource(const char *path, uint16_t width, uint16_t height);
