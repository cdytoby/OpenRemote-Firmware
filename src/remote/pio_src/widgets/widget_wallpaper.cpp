#include "widgets/widget_wallpaper.h"

#include <Arduino.h>
#include <lvgl.h>
#include <SD.h>

#include "storage/sd_card.h"
#include "widgets/widget_settings.h"

struct WidgetWallpaperCacheEntry {
  char path[96];
  uint8_t *pixels;
  lv_img_dsc_t descriptor;
};

// A page can show all three widget types, then the user can expand each one
// without rebuilding the page. Keep all three compact and all three expanded
// assets available so the second and third full-screen views do not fall back
// to the page theme after the first expanded image consumes the last slot.
// Custom widgets bring wallpapers of their own, so leave room beyond those.
static const uint8_t WIDGET_WALLPAPER_CACHE_COUNT = 12;
static WidgetWallpaperCacheEntry widgetWallpaperCache[WIDGET_WALLPAPER_CACHE_COUNT] = {};

void clearWidgetWallpaperCache() {
  lv_img_cache_invalidate_src(nullptr);
  for (uint8_t i = 0; i < WIDGET_WALLPAPER_CACHE_COUNT; i++) {
    if (widgetWallpaperCache[i].pixels) free(widgetWallpaperCache[i].pixels);
    widgetWallpaperCache[i] = {};
  }
}

const char *widgetWallpaperPath(uint8_t kind, bool expanded) {
  if (kind == WIDGET_WEATHER) {
    return expanded ? widgetSettings.weatherExpandedWallpaper
                    : widgetSettings.weatherWallpaper;
  }
  if (kind == WIDGET_BATTERY) {
    return expanded ? widgetSettings.batteryExpandedWallpaper
                    : widgetSettings.batteryWallpaper;
  }
  if (kind == WIDGET_POWER) {
    return expanded ? widgetSettings.powerExpandedWallpaper
                    : widgetSettings.powerWallpaper;
  }
  return expanded ? widgetSettings.mediaExpandedWallpaper
                  : widgetSettings.mediaWallpaper;
}

const void *widgetWallpaperSource(const char *path, uint16_t width, uint16_t height) {
  if (!path || !path[0] || !sdReady || !SD.exists(path)) return nullptr;
  for (uint8_t i = 0; i < WIDGET_WALLPAPER_CACHE_COUNT; i++) {
    if (widgetWallpaperCache[i].pixels &&
        strcmp(widgetWallpaperCache[i].path, path) == 0) {
      return &widgetWallpaperCache[i].descriptor;
    }
  }
  uint8_t slot = WIDGET_WALLPAPER_CACHE_COUNT;
  for (uint8_t i = 0; i < WIDGET_WALLPAPER_CACHE_COUNT; i++) {
    if (!widgetWallpaperCache[i].pixels) { slot = i; break; }
  }
  if (slot >= WIDGET_WALLPAPER_CACHE_COUNT) return nullptr;
  const size_t expected = (size_t)width * height * sizeof(uint16_t);
  File file = SD.open(path, FILE_READ);
  if (!file || file.size() != expected) {
    if (file) file.close();
    return nullptr;
  }
  uint8_t *pixels = static_cast<uint8_t *>(psramFound() ? ps_malloc(expected) : malloc(expected));
  if (!pixels || file.read(pixels, expected) != expected) {
    if (pixels) free(pixels);
    file.close();
    return nullptr;
  }
  file.close();
  WidgetWallpaperCacheEntry &entry = widgetWallpaperCache[slot];
  strlcpy(entry.path, path, sizeof(entry.path));
  entry.pixels = pixels;
  entry.descriptor.header.always_zero = 0;
  entry.descriptor.header.w = width;
  entry.descriptor.header.h = height;
  entry.descriptor.header.cf = LV_IMG_CF_TRUE_COLOR;
  entry.descriptor.data_size = expected;
  entry.descriptor.data = pixels;
  return &entry.descriptor;
}
