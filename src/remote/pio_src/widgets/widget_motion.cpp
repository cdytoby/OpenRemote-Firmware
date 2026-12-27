#include "widgets/widget_motion.h"

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_fullscreen.h"
#include "widgets/widget_media.h"
#include "widgets/widget_settings.h"

WidgetMotion widgetMotions[MAX_WIDGET_MOTIONS] = {};
uint8_t widgetMotionCount = 0;
WidgetMotion widgetExpandedMotion = {};

void clearWidgetMotion(WidgetMotion &motion) {
  lv_anim_del(&motion, nullptr);
  memset(&motion, 0, sizeof(motion));
}

void clearWidgetMotions() {
  for (uint8_t i = 0; i < MAX_WIDGET_MOTIONS; i++) clearWidgetMotion(widgetMotions[i]);
  widgetMotionCount = 0;
}

/* ------------------------------------------------ animated media element *
   A custom widget with media beside other elements can show the media only
   while something is playing, and can let the media take over the whole
   widget while it plays. Both follow playback, so both animate: the cells
   glide to their new shares, and a takeover pushes the shared cells out to
   the left while the full media face slides in from the right, reversing
   when playback stops. Only position and size move - nothing fades - so the
   panel never has to blend a translucent layer, which is what made the
   charging overlay flicker.
 * ---------------------------------------------------------------------- */
static const uint16_t WIDGET_MOTION_MS = 380;

static bool widgetMotionValid(const WidgetMotion *motion) {
  return motion && motion->card && lv_obj_is_valid(motion->card);
}

// Places the cells for the current share: media from nothing to an equal part.
void layoutWidgetMotion(WidgetMotion *motion) {
  if (!widgetMotionValid(motion) || !motion->count) return;
  int length = motion->length;
  int equal = length / motion->count;
  int mediaLength = (motion->share * equal) / 256;
  int others = motion->count - 1;
  int otherLength = others ? (length - mediaLength) / others : length;
  int position = 0;
  for (uint8_t i = 0; i < motion->count; i++) {
    int size = i == motion->mediaIndex ? mediaLength : otherLength;
    if (i == motion->count - 1) size = length - position;
    if (size < 0) size = 0;
    lv_obj_t *cell = motion->cells[i];
    if (cell && lv_obj_is_valid(cell)) {
      if (motion->expanded) {
        lv_obj_set_pos(cell, 0, motion->top + position);
        lv_obj_set_size(cell, motion->width, size);
      } else {
        lv_obj_set_pos(cell, position, 0);
        lv_obj_set_size(cell, size, motion->height);
      }
    }
    lv_obj_t *divider = i ? motion->dividers[i] : nullptr;
    if (divider && lv_obj_is_valid(divider)) {
      // A divider on the very edge would be a stray line beside a hidden cell.
      if (position <= 2 || position >= length - 2) lv_obj_add_flag(divider, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_clear_flag(divider, LV_OBJ_FLAG_HIDDEN);
      if (motion->expanded) lv_obj_set_y(divider, motion->top + position);
      else lv_obj_set_x(divider, position);
    }
    position += size;
  }
}

void positionWidgetTakeover(WidgetMotion *motion) {
  if (!widgetMotionValid(motion)) return;
  int offset = (motion->push * motion->width) / 256;
  if (motion->stage && lv_obj_is_valid(motion->stage)) lv_obj_set_x(motion->stage, -offset);
  if (motion->takeover && lv_obj_is_valid(motion->takeover)) {
    lv_obj_set_x(motion->takeover, motion->width - offset);
  }
}

static void widgetShareAnimExec(void *var, int32_t value) {
  WidgetMotion *motion = static_cast<WidgetMotion *>(var);
  motion->share = (int16_t)value;
  layoutWidgetMotion(motion);
}

static void widgetPushAnimExec(void *var, int32_t value) {
  WidgetMotion *motion = static_cast<WidgetMotion *>(var);
  motion->push = (int16_t)value;
  positionWidgetTakeover(motion);
}

static void startWidgetMotionAnim(WidgetMotion *motion, lv_anim_exec_xcb_t exec,
                                  int32_t from, int32_t to) {
  lv_anim_del(motion, exec);
  if (from == to) {
    exec(motion, to);
    return;
  }
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, motion);
  lv_anim_set_exec_cb(&animation, exec);
  lv_anim_set_values(&animation, from, to);
  lv_anim_set_time(&animation, WIDGET_MOTION_MS);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
  lv_anim_start(&animation);
}

// Moves a widget towards what playback now calls for, animating the change.
static void updateWidgetMotion(WidgetMotion *motion) {
  if (!widgetMotionValid(motion) || motion->custom >= customWidgetCount) return;
  const CustomWidget &widget = customWidgets[motion->custom];
  bool data = widgetMediaHasData();
  bool wantShown = !widget.mediaWhenPlaying || data;
  bool wantTakeover = widget.mediaTakeover && data && motion->takeover;

  if (wantTakeover != motion->takenOver) {
    motion->takenOver = wantTakeover;
    if (!wantTakeover && wantShown != motion->mediaShown) {
      // Coming back: the cells are still out of view to the left, so settle
      // their shares before they slide back in.
      lv_anim_del(motion, widgetShareAnimExec);
      motion->mediaShown = wantShown;
      motion->share = wantShown ? 256 : 0;
      layoutWidgetMotion(motion);
    }
    startWidgetMotionAnim(motion, widgetPushAnimExec, motion->push, wantTakeover ? 256 : 0);
    return;
  }
  if (wantShown == motion->mediaShown) return;
  if (motion->takenOver) {
    // Behind the media: change it unseen, once the push has finished.
    if (lv_anim_get(motion, widgetPushAnimExec)) return;
    motion->mediaShown = wantShown;
    motion->share = wantShown ? 256 : 0;
    layoutWidgetMotion(motion);
    return;
  }
  motion->mediaShown = wantShown;
  startWidgetMotionAnim(motion, widgetShareAnimExec, motion->share, wantShown ? 256 : 0);
}

void updateWidgetMotions() {
  for (uint8_t i = 0; i < widgetMotionCount; i++) updateWidgetMotion(&widgetMotions[i]);
  if (widgetExpandedOverlay && !widgetExpandedClosing) updateWidgetMotion(&widgetExpandedMotion);
}
