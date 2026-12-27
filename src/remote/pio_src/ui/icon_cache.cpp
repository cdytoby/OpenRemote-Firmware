#include "ui/icon_cache.h"

#include <Arduino.h>
#include <lvgl.h>
#include <strings.h>

#include "ui/page_ui.h"

void clearPageIconCache() {
  if (!boundPageUi) return;
  lv_img_cache_invalidate_src(nullptr);
  for (uint8_t i = 0; i < boundPageUi->iconCacheCount; i++) {
    free(boundPageUi->iconCache[i].pixels);
    boundPageUi->iconCache[i] = {};
  }
  boundPageUi->iconCacheCount = 0;
}

const void *cachedPageIconSource(const char *path) {
  if (!boundPageUi || !path || !path[0]) return path;
  for (uint8_t i = 0; i < boundPageUi->iconCacheCount; i++) {
    if (strcmp(boundPageUi->iconCache[i].path, path) == 0) {
      return &boundPageUi->iconCache[i].descriptor;
    }
  }
  const char *extension = strrchr(path, '.');
  if (!extension || strcasecmp(extension, ".png") != 0 ||
      boundPageUi->iconCacheCount >= MAX_PAGE_ICON_CACHE) return path;

  lv_img_decoder_dsc_t decoded;
  if (lv_img_decoder_open(&decoded, path, lv_color_black(), 0) != LV_RES_OK ||
      !decoded.img_data || decoded.header.cf != LV_IMG_CF_TRUE_COLOR_ALPHA) {
    lv_img_decoder_close(&decoded);
    return path;
  }

  size_t bytes = LV_IMG_BUF_SIZE_TRUE_COLOR_ALPHA(decoded.header.w, decoded.header.h);
  uint8_t *pixels = static_cast<uint8_t *>(psramFound() ? ps_malloc(bytes) : malloc(bytes));
  if (!pixels) {
    lv_img_decoder_close(&decoded);
    return path;
  }
  memcpy(pixels, decoded.img_data, bytes);

  CachedPageIcon &entry = boundPageUi->iconCache[boundPageUi->iconCacheCount++];
  strlcpy(entry.path, path, sizeof(entry.path));
  entry.pixels = pixels;
  entry.descriptor.header = decoded.header;
  entry.descriptor.data_size = bytes;
  entry.descriptor.data = pixels;
  lv_img_decoder_close(&decoded);
  return &entry.descriptor;
}
