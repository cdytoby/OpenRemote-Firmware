#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "model/device.h"
#include "model/macro.h"

static const uint8_t MAX_PAGE_ICON_CACHE = 12;

struct UiCommandBinding {
  DeviceCommand *command;
  Macro *macro;
  uint8_t deviceButton;   // device index of a device button, else NO_DEVICE_BUTTON
  bool repeat;
  bool leavesActivity;
};

struct CachedPageIcon {
  char path[96];
  uint8_t *pixels;
  lv_img_dsc_t descriptor;
};

struct PageUi {
  lv_obj_t *tile = nullptr;
  lv_obj_t *root = nullptr;
  lv_obj_t *wallpaper = nullptr;
  lv_obj_t *content = nullptr;
  // No topBar, dots, statusPill or its contents here any more - they are one
  // object each, shared by every slot (see their creation beside pageDotsBar
  // and renderTopBar()), not per-tile state.
  //
  // The title each slot last rendered, though, is still per-slot. A swipe
  // between already-rendered tiles does not re-render anything, so the one
  // shared bar has to be told which name to show; before 5.80 each tile
  // simply carried its own bar and its own title with it.
  char title[40] = "";
  bool allowDevices = false;
  uint16_t *wallpaperPixels = nullptr;
  lv_img_dsc_t wallpaperDescriptor = {};
  char themePath[72] = "";
  CachedPageIcon iconCache[MAX_PAGE_ICON_CACHE] = {};
  uint8_t iconCacheCount = 0;
  // PSRAM, not internal RAM. As a fixed array this was
  // MAX_DEVICE_COMMANDS * 12 bytes in EVERY one of the four PageUi slots -
  // 9,600 bytes of internal heap at the current 200-command ceiling, and it
  // grew by 7,200 of those when 3.26 raised that ceiling from 50.
  //
  // Internal heap is what the Wi-Fi driver and the HTTP server allocate from,
  // and it was measured at 10,636 bytes free with WebConfig unable to serve a
  // single request while its loop ran normally. These bindings are only ever
  // read while rendering a page, so PSRAM is the right home for them and the
  // internal heap is better spent on the radio.
  UiCommandBinding *commandBindings = nullptr;
};

static const uint8_t PAGE_SLOT_COUNT = 4;

extern lv_obj_t *screenRoot;
extern lv_obj_t *wallpaper;
extern lv_obj_t *topBar;
extern lv_obj_t *content;
extern PageUi pageUi[PAGE_SLOT_COUNT];
extern PageUi *boundPageUi;
extern lv_obj_t *uiRoot;
