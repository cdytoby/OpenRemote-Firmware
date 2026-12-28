#include "ui/wallpaper.h"

#include <Arduino.h>
#include <lvgl.h>
#include <SD.h>
#include "ui/cinema_wallpaper.h"

#include "display/lcd_panel.h"
#include "model/runtime_theme.h"
#include "storage/sd_card.h"
#include "ui/page_ui.h"

// applyRuntimeTheme() below has a fast path that reuses a page slot's already-
// decoded PSRAM wallpaper whenever the requested path is unchanged from what
// that slot last loaded (strcmp(path, boundPageUi->themePath) == 0) - it never
// re-reads the file, on the reasonable assumption that the same SD path still
// holds the same pixels. Editing an existing theme's image (WebConfig's crop/
// zoom editor) breaks that assumption: the .rgb565 gets re-uploaded to that
// exact same path (the theme's id, and therefore its runtimePath, doesn't
// change), so nothing about the path differs and the fast path keeps handing
// out stale pixels indefinitely - visible as WebConfig's own preview updating
// correctly (it just re-fetches the PNG, no cache) while the LCD keeps
// showing the pre-edit wallpaper until a reboot. Call this right after a
// theme .rgb565 upload completes so any page slot currently holding that path
// drops its cached pixels and is forced to re-read fresh bytes next render.
void invalidateWallpaperCacheForPath(const String &path) {
  if (!path.length()) return;
  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) {
    PageUi &slot = pageUi[i];
    if (slot.wallpaperPixels && path == slot.themePath) {
      if (slot.wallpaper) lv_img_set_src(slot.wallpaper, nullptr);
      lv_img_cache_invalidate_src(&slot.wallpaperDescriptor);
      free(slot.wallpaperPixels);
      slot.wallpaperPixels = nullptr;
      memset(&slot.wallpaperDescriptor, 0, sizeof(slot.wallpaperDescriptor));
      slot.themePath[0] = '\0';
    }
  }
}

bool applyRuntimeTheme(const char *path) {
  if (!boundPageUi || !wallpaper) return false;
  activeRuntimeThemeStyle = findRuntimeThemeStyle(path);
  if (path && strcmp(path, "builtin:burnt-orange") == 0) {
    if (boundPageUi->wallpaperPixels) {
      lv_img_set_src(wallpaper, nullptr);
      lv_img_cache_invalidate_src(&boundPageUi->wallpaperDescriptor);
      free(boundPageUi->wallpaperPixels);
      boundPageUi->wallpaperPixels = nullptr;
      memset(&boundPageUi->wallpaperDescriptor, 0,
             sizeof(boundPageUi->wallpaperDescriptor));
    }
    strlcpy(boundPageUi->themePath, path, sizeof(boundPageUi->themePath));
    lv_img_set_src(wallpaper, &cinemaWallpaper);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
    return true;
  }
  if (path && path[0] && boundPageUi->wallpaperPixels &&
      strcmp(path, boundPageUi->themePath) == 0) {
    lv_img_set_src(wallpaper, &boundPageUi->wallpaperDescriptor);
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
    return true;
  }
  if (!path || !path[0] || !sdReady || !SD.exists(path)) {
    if (boundPageUi->wallpaperPixels) {
      lv_img_set_src(wallpaper, nullptr);
      lv_img_cache_invalidate_src(&boundPageUi->wallpaperDescriptor);
      free(boundPageUi->wallpaperPixels);
      boundPageUi->wallpaperPixels = nullptr;
      memset(&boundPageUi->wallpaperDescriptor, 0,
             sizeof(boundPageUi->wallpaperDescriptor));
    }
    boundPageUi->themePath[0] = '\0';
    lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
    return false;
  }
  File file = SD.open(path, FILE_READ);
  const size_t expected = LCD_W * LCD_H * sizeof(uint16_t);
  if (!file || file.size() != expected) {
    if (file) file.close();
    lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
    return false;
  }
  uint16_t *pixels = static_cast<uint16_t *>(ps_malloc(expected));
  if (!pixels || file.read(reinterpret_cast<uint8_t *>(pixels), expected) != expected) {
    if (pixels) free(pixels);
    file.close();
    lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
    return false;
  }
  file.close();
  if (boundPageUi->wallpaperPixels) {
    lv_img_set_src(wallpaper, nullptr);
    lv_img_cache_invalidate_src(&boundPageUi->wallpaperDescriptor);
    free(boundPageUi->wallpaperPixels);
  }
  boundPageUi->wallpaperPixels = pixels;
  boundPageUi->wallpaperDescriptor.header.always_zero = 0;
  boundPageUi->wallpaperDescriptor.header.w = LCD_W;
  boundPageUi->wallpaperDescriptor.header.h = LCD_H;
  boundPageUi->wallpaperDescriptor.header.cf = LV_IMG_CF_TRUE_COLOR;
  boundPageUi->wallpaperDescriptor.data_size = expected;
  boundPageUi->wallpaperDescriptor.data =
    reinterpret_cast<const uint8_t *>(boundPageUi->wallpaperPixels);
  strlcpy(boundPageUi->themePath, path, sizeof(boundPageUi->themePath));
  lv_img_set_src(wallpaper, &boundPageUi->wallpaperDescriptor);
  lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
  return true;
}

void setCinematicBackground(bool enabled) {
  if (!wallpaper) return;
  if (enabled && boundPageUi &&
      (boundPageUi->wallpaperPixels || boundPageUi->themePath[0])) {
    lv_obj_clear_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_HIDDEN);
  }
}
