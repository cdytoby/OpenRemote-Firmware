#include "ui/settings/settings_transition.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "ui/page_ui.h"

// Set by openSettingsView() only, and consumed once by renderCurrentPage():
// 0 = next settings render is a plain in-place refresh (e.g. a Wi-Fi scan
// result updating the current page), +1/-1 = an actual navigation to a
// different settingsView, which should push/pop-slide like iOS instead.
int8_t pendingSettingsSlideDirection = 0;

void pageTranslateAnimation(void *target, int32_t value) {
  lv_obj_t *obj = static_cast<lv_obj_t *>(target);
  if (obj && lv_obj_is_valid(obj)) lv_obj_set_style_translate_x(obj, value, 0);
}

void pageOpacityAnimation(void *target, int32_t value) {
  lv_obj_t *obj = static_cast<lv_obj_t *>(target);
  if (obj && lv_obj_is_valid(obj)) lv_obj_set_style_opa(obj, (lv_opa_t)value, 0);
}

// iOS-style push/pop transition between settings pages, Omote menu style
// only. OpenRemote_2.0 has no such navigation (it's one flat scrolling tab),
// so there's nothing to match here - this recreates the iPhone Settings
// app's push/pop feel on top of 1.0's existing per-view sub-pages. Snapshots
// the outgoing content/topBar into temporary images, lets the normal
// clean-and-rebuild draw the new view at rest, then slides the new view in
// from the edge while the snapshot slides fully off the opposite edge.
static lv_obj_t *settingsSlideOutgoingContent = nullptr;
static lv_obj_t *settingsSlideOutgoingTopBar = nullptr;
static lv_img_dsc_t *settingsSlideSnapshotContent = nullptr;
static lv_img_dsc_t *settingsSlideSnapshotTopBar = nullptr;

static void settingsSlideAnimReady_cb(lv_anim_t *a) {
  if (settingsSlideOutgoingContent && lv_obj_is_valid(settingsSlideOutgoingContent)) {
    lv_obj_del(settingsSlideOutgoingContent);
  }
  if (settingsSlideOutgoingTopBar && lv_obj_is_valid(settingsSlideOutgoingTopBar)) {
    lv_obj_del(settingsSlideOutgoingTopBar);
  }
  settingsSlideOutgoingContent = nullptr;
  settingsSlideOutgoingTopBar = nullptr;
  if (settingsSlideSnapshotContent) {
    lv_snapshot_free(settingsSlideSnapshotContent);
    settingsSlideSnapshotContent = nullptr;
  }
  if (settingsSlideSnapshotTopBar) {
    lv_snapshot_free(settingsSlideSnapshotTopBar);
    settingsSlideSnapshotTopBar = nullptr;
  }
}

static void startSettingsSlideAnim(lv_obj_t *obj, int32_t from, int32_t to, lv_anim_ready_cb_t readyCb = nullptr) {
  if (!obj) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, obj);
  lv_anim_set_exec_cb(&a, pageTranslateAnimation);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_time(&a, 220);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  if (readyCb) lv_anim_set_ready_cb(&a, readyCb);
  lv_anim_start(&a);
}

// Call before lv_obj_clean() destroys the outgoing view's widgets.
void beginSettingsSlideTransition(int8_t direction) {
  settingsSlideSnapshotContent = lv_snapshot_take(content, LV_IMG_CF_TRUE_COLOR);
  if (settingsSlideSnapshotContent) {
    settingsSlideOutgoingContent = lv_img_create(lv_obj_get_parent(content));
    lv_img_set_src(settingsSlideOutgoingContent, settingsSlideSnapshotContent);
    lv_obj_set_pos(settingsSlideOutgoingContent, lv_obj_get_x(content), lv_obj_get_y(content));
    lv_obj_clear_flag(settingsSlideOutgoingContent, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(settingsSlideOutgoingContent, LV_OBJ_FLAG_SCROLLABLE);
  }
  settingsSlideSnapshotTopBar = lv_snapshot_take(topBar, LV_IMG_CF_TRUE_COLOR);
  if (settingsSlideSnapshotTopBar) {
    settingsSlideOutgoingTopBar = lv_img_create(lv_obj_get_parent(topBar));
    lv_img_set_src(settingsSlideOutgoingTopBar, settingsSlideSnapshotTopBar);
    lv_obj_set_pos(settingsSlideOutgoingTopBar, lv_obj_get_x(topBar), lv_obj_get_y(topBar));
    lv_obj_clear_flag(settingsSlideOutgoingTopBar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(settingsSlideOutgoingTopBar, LV_OBJ_FLAG_SCROLLABLE);
  }
  // Forward (push): the new, real content should draw over the departing
  // snapshot. Back (pop): the departing snapshot draws over the page
  // beneath it as it slides away, matching iOS's stack-based reveal.
  if (direction > 0) {
    if (settingsSlideOutgoingContent) lv_obj_move_background(settingsSlideOutgoingContent);
    if (settingsSlideOutgoingTopBar) lv_obj_move_background(settingsSlideOutgoingTopBar);
  } else {
    if (settingsSlideOutgoingContent) lv_obj_move_foreground(settingsSlideOutgoingContent);
    if (settingsSlideOutgoingTopBar) lv_obj_move_foreground(settingsSlideOutgoingTopBar);
  }
}

// Call after the new view has been fully rendered into content/topBar.
void finishSettingsSlideTransition(int8_t direction) {
  if (!settingsSlideOutgoingContent && !settingsSlideOutgoingTopBar) return;
  int32_t offscreen = direction > 0 ? LCD_W : -LCD_W;
  lv_obj_set_style_translate_x(content, offscreen, 0);
  lv_obj_set_style_translate_x(topBar, offscreen, 0);
  bool readyCbAssigned = false;
  if (settingsSlideOutgoingContent) {
    startSettingsSlideAnim(settingsSlideOutgoingContent, 0, -offscreen, settingsSlideAnimReady_cb);
    readyCbAssigned = true;
  }
  if (settingsSlideOutgoingTopBar) {
    startSettingsSlideAnim(settingsSlideOutgoingTopBar, 0, -offscreen, readyCbAssigned ? nullptr : settingsSlideAnimReady_cb);
  }
  startSettingsSlideAnim(content, offscreen, 0);
  startSettingsSlideAnim(topBar, offscreen, 0);
}
