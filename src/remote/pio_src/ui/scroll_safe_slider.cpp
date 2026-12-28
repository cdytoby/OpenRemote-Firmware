#include "ui/scroll_safe_slider.h"

#include <Arduino.h>
#include <lvgl.h>

ScrollSafeSliderState scrollSafeSliderStates[MAX_SCROLL_SAFE_SLIDERS] = {};
uint8_t scrollSafeSliderCount = 0;

// OMOTE-style rows nest sliders inside a card container that sits between
// the slider and the page's actual scrollable area, so the slider's direct
// parent is no longer the thing that should scroll (see scrollSafeSliderEvent
// below) - walk up to the nearest ancestor that is actually scrollable.
static lv_obj_t *findScrollableAncestor(lv_obj_t *obj) {
  lv_obj_t *parent = lv_obj_get_parent(obj);
  while (parent) {
    if (lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE)) return parent;
    parent = lv_obj_get_parent(parent);
  }
  return nullptr;
}

static void restoreScrollSafeSlider(lv_obj_t *slider, ScrollSafeSliderState *state) {
  if (!slider || !state || state->restoring ||
      lv_slider_get_value(slider) == state->committedValue) return;
  state->restoring = true;
  lv_slider_set_value(slider, state->committedValue, LV_ANIM_OFF);
  state->restoring = false;
}

static void scrollSafeSliderEvent(lv_event_t *e) {
  ScrollSafeSliderState *state =
    static_cast<ScrollSafeSliderState *>(lv_event_get_user_data(e));
  lv_obj_t *slider = lv_event_get_target(e);
  if (!state || state->restoring) return;
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) {
    state->tracking = true;
    state->horizontal = false;
    state->vertical = false;
    lv_indev_t *indev = lv_indev_get_act();
    if (indev) lv_indev_get_point(indev, &state->startPoint);
    state->lastPoint = state->startPoint;
    restoreScrollSafeSlider(slider, state);
  } else if (code == LV_EVENT_PRESSING && state->tracking) {
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) return;
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    int dx = abs((int)point.x - (int)state->startPoint.x);
    int dy = abs((int)point.y - (int)state->startPoint.y);
    if (!state->horizontal && !state->vertical && max(dx, dy) >= 6) {
      state->horizontal = dx > dy;
      state->vertical = !state->horizontal;
    }
    if (!state->horizontal) restoreScrollSafeSlider(slider, state);
    if (state->vertical) {
      // Once vertical intent is locked in, LVGL still treats the slider
      // (not its parent list) as this touch's owner and never hands the
      // parent a scroll on its own - drive it directly, or the page simply
      // refuses to move for any drag that starts on top of a slider.
      lv_coord_t deltaY = point.y - state->lastPoint.y;
      if (deltaY != 0) {
        lv_obj_t *scrollTarget = findScrollableAncestor(slider);
        if (scrollTarget) lv_obj_scroll_by(scrollTarget, 0, deltaY, LV_ANIM_OFF);
      }
    }
    state->lastPoint = point;
  } else if (code == LV_EVENT_VALUE_CHANGED) {
    // This whole mechanism exists to tell "dragging the slider" apart from
    // "a touch that started on the slider but turns out to be scrolling
    // the list" - state->tracking/horizontal only ever get set from a real
    // touch press+drag (above). A D-pad Left/Right key press goes through
    // neither: LVGL's own slider key handling changes the value and fires
    // this event directly, with no LV_EVENT_PRESSED/PRESSING ever seen
    // here first - so every keypad-driven change was landing in the
    // "wasn't a confirmed horizontal drag" branch below and being
    // reverted straight back, immediately undoing it. There is no
    // scroll-vs-adjust ambiguity to resolve for a discrete keypress the
    // way there is for a touch drag, so it's accepted unconditionally.
    lv_indev_t *activeIndev = lv_indev_get_act();
    bool keypadDriven = activeIndev && lv_indev_get_type(activeIndev) == LV_INDEV_TYPE_KEYPAD;
    if (keypadDriven) {
      state->committedValue = lv_slider_get_value(slider);
    } else if (!state->tracking || !state->horizontal) {
      restoreScrollSafeSlider(slider, state);
    }
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    if (state->horizontal) state->committedValue = lv_slider_get_value(slider);
    else restoreScrollSafeSlider(slider, state);
    state->tracking = false;
    state->horizontal = false;
    state->vertical = false;
  }
}

void attachScrollSafeSlider(lv_obj_t *slider, int32_t initialValue) {
  if (!slider || scrollSafeSliderCount >= MAX_SCROLL_SAFE_SLIDERS) return;
  ScrollSafeSliderState *state = &scrollSafeSliderStates[scrollSafeSliderCount++];
  memset(state, 0, sizeof(*state));
  state->committedValue = initialValue;
  lv_obj_add_flag(slider, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(slider, scrollSafeSliderEvent, LV_EVENT_ALL, state);
}
