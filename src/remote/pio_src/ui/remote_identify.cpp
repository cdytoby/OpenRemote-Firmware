#include "ui/remote_identify.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "network/network_stack.h"

volatile bool remoteIdentifyRequested = false;
static lv_obj_t *remoteIdentifyOverlay = nullptr;
static uint8_t remoteIdentifyPhase = 0;
static unsigned long remoteIdentifyNextMs = 0;

void serviceRemoteIdentify(unsigned long now) {
  if (remoteIdentifyRequested) {
    remoteIdentifyRequested = false;
    if (!webConfigQrPageActive()) return;
    if (remoteIdentifyOverlay && lv_obj_is_valid(remoteIdentifyOverlay)) {
      lv_obj_del(remoteIdentifyOverlay);
    }
    remoteIdentifyOverlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(remoteIdentifyOverlay);
    lv_obj_set_pos(remoteIdentifyOverlay, 0, 0);
    lv_obj_set_size(remoteIdentifyOverlay, LCD_W, LCD_H);
    lv_obj_set_style_bg_opa(remoteIdentifyOverlay, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(remoteIdentifyOverlay, lv_color_white(), 0);
    lv_obj_clear_flag(remoteIdentifyOverlay, LV_OBJ_FLAG_SCROLLABLE);
    remoteIdentifyPhase = 0;
    remoteIdentifyNextMs = now + 140UL;
    lv_obj_move_foreground(remoteIdentifyOverlay);
    lv_obj_invalidate(remoteIdentifyOverlay);
  }
  if (!remoteIdentifyOverlay || !lv_obj_is_valid(remoteIdentifyOverlay)) return;
  if ((int32_t)(now - remoteIdentifyNextMs) < 0) return;
  remoteIdentifyPhase++;
  if (remoteIdentifyPhase >= 8 || !webConfigQrPageActive()) {
    lv_obj_del(remoteIdentifyOverlay);
    remoteIdentifyOverlay = nullptr;
    // The QR objects stayed alive underneath the opaque flash layer.  A full
    // invalidation redraws that exact page; it cannot strand a white screen.
    lv_obj_invalidate(lv_scr_act());
    return;
  }
  lv_obj_set_style_bg_color(remoteIdentifyOverlay,
    (remoteIdentifyPhase & 1U) ? lv_color_black() : lv_color_white(), 0);
  lv_obj_invalidate(remoteIdentifyOverlay);
  remoteIdentifyNextMs = now + 140UL;
}
