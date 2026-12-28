#pragma once

#include <Arduino.h>

void invalidateWallpaperCacheForPath(const String &path);
bool applyRuntimeTheme(const char *path);
void setCinematicBackground(bool enabled);
