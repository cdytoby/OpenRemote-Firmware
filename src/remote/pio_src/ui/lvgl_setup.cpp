#include "ui/lvgl_setup.h"

#include <Arduino.h>
#include <lvgl.h>

#include "control/held_commands.h"
#include "display/display_drivers.h"
#include "display/display_flush.h"
#include "display/lcd_panel.h"
#include "input/touch_input.h"
#include "ui/lvgl_sd_driver.h"
#include "ui/page_snapshots.h"
#include "ui/physical_nav.h"

// Persistent native LVGL tiles are transferred through two DMA-safe 32-row
// buffers. This remains true double buffering, while keeping each parallel-bus
// transaction within the proven transfer size used by firmware 2.09/2.15.
static lv_disp_draw_buf_t drawBuf;
static lv_color_t lvFallbackBuf1[LCD_W * 32];
static lv_color_t lvFallbackBuf2[LCD_W * 32];
static lv_color_t *lvBuf1 = lvFallbackBuf1;
static lv_color_t *lvBuf2 = lvFallbackBuf2;
static uint32_t lvDrawBufferPixels = LCD_W * 32;
static lv_disp_drv_t dispDrv;
static lv_indev_drv_t touchDrv;

static lv_fs_drv_t sdLvglFsDriver;

void setupLvgl() {
  lv_init();
  // A decoded 64x64 RGBA PNG consumes roughly 12 KB in LVGL's 64 KB heap.
  // Multiple cache entries starve image decoding and produce white boxes.
  lv_img_cache_set_size(1);
  lv_fs_drv_init(&sdLvglFsDriver);
  sdLvglFsDriver.letter = 'S';
  sdLvglFsDriver.ready_cb = lvSdReady;
  sdLvglFsDriver.open_cb = lvSdOpen;
  sdLvglFsDriver.close_cb = lvSdClose;
  sdLvglFsDriver.read_cb = lvSdRead;
  sdLvglFsDriver.seek_cb = lvSdSeek;
  sdLvglFsDriver.tell_cb = lvSdTell;
  lv_fs_drv_register(&sdLvglFsDriver);

  lvBuf1 = lvFallbackBuf1;
  // Arduino_GFX's flush is synchronous (no DMA in flight when it returns), so
  // there is nothing for a second buffer to overlap with - it is always
  // effectively single-buffered there regardless of lcdBufferMode.
  bool useDoubleBuffer = activeDisplayDriver == 0 && lcdBufferMode != 0;
  lvBuf2 = useDoubleBuffer ? lvFallbackBuf2 : nullptr;
  lvDrawBufferPixels = LCD_W * 32;
  if (displayColourLutActive) ensureDisplayFlushBuffers(lvDrawBufferPixels);
  lv_disp_draw_buf_init(&drawBuf, lvBuf1, lvBuf2, lvDrawBufferPixels);

  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = LCD_W;
  dispDrv.ver_res = LCD_H;
  dispDrv.flush_cb = lvFlush;
  dispDrv.monitor_cb = lvMonitor;
  dispDrv.rounder_cb = lvInvalidateObserver;
  dispDrv.draw_buf = &drawBuf;
  dispDrv.full_refresh = 0;
  lv_disp_drv_register(&dispDrv);
  Serial.printf("LVGL display: persistent tile strip, dual 32-row DMA buffers, %lu pixels each, PSRAM free=%lu\n",
                (unsigned long)lvDrawBufferPixels,
                (unsigned long)ESP.getFreePsram());

  lv_indev_drv_init(&touchDrv);
  touchDrv.type = LV_INDEV_TYPE_POINTER;
  touchDrv.read_cb = lvTouchRead;
  touchDrv.long_press_time = IR_REPEAT_DELAY_MS;
  touchDrv.long_press_repeat_time = IR_REPEAT_INTERVAL_MS;
  touchDrv.scroll_limit = LV_INDEV_DEF_SCROLL_LIMIT;
  touchDrv.scroll_throw = LV_INDEV_DEF_SCROLL_THROW;
  touchInputDevice = lv_indev_drv_register(&touchDrv);

  physicalNavGroup = lv_group_create();
  lv_group_set_focus_cb(physicalNavGroup, physicalNavFocusChanged);
  physicalNavModalGroup = lv_group_create();
  lv_group_set_focus_cb(physicalNavModalGroup, physicalNavFocusChanged);
  lv_indev_drv_init(&physicalNavDrv);
  physicalNavDrv.type = LV_INDEV_TYPE_KEYPAD;
  physicalNavDrv.read_cb = physicalNavReadCb;
  physicalNavInputDevice = lv_indev_drv_register(&physicalNavDrv);
  lv_indev_set_group(physicalNavInputDevice, physicalNavGroup);
}
