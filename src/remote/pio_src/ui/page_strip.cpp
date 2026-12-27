#include "ui/page_strip.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_stack.h"
#include "input/touch_input.h"
#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/navigation.h"
#include "ui/page_dots.h"
#include "ui/page_transition.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/battery_card.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"

lv_dir_t pageSwipeDirections[PAGE_SLOT_COUNT] = {};

// Set by lvTouchRead() when a press becomes a page flick (5.94); acted on
// from loop() by servicePageFlick(). +1 the page to the right, -1 the left.
bool pageFlickHandled = false;
int8_t pageFlickPending = 0;

// True when the current touch began on a control that is dragged sideways -
// a slider, arc, roller, switch or dropdown, or anything inside one. Neither
// the Settings back swipe nor a page flick may take such a touch. Read from
// lvTouchRead(), before LVGL processes the sample, so act_obj is still the
// object the finger pressed.
bool touchStartedOnSidewaysControl() {
  if (!touchInputDevice) return false;
  lv_obj_t *obj = touchInputDevice->proc.types.pointer.act_obj;
  for (uint8_t depth = 0; obj && depth < 4; depth++) {
    if (lv_obj_check_type(obj, &lv_slider_class) || lv_obj_check_type(obj, &lv_arc_class) ||
        lv_obj_check_type(obj, &lv_roller_class) || lv_obj_check_type(obj, &lv_switch_class) ||
        lv_obj_check_type(obj, &lv_dropdown_class)) return true;
    obj = lv_obj_get_parent(obj);
  }
  return false;
}

lv_obj_t *pageStrip = nullptr;
bool pageStripChangePending = false;
uint8_t pageStripPendingPage = 1;
bool pageStripRebuildPending = false;
bool pageStripRendering = false;

void pageStripScrollEvent(lv_event_t *e) {
  (void)e;
  positionPageDotsActive();
}

void pageStripGestureEvent(lv_event_t *e) {
  (void)e;
  if (pageSwipeStyle == PAGE_SWIPE_GLIDE || pageTransitionActive) return;
  lv_indev_t *indev = lv_indev_get_act();
  if (!indev || currentPage >= pageCount || currentPage >= PAGE_SLOT_COUNT) return;
  lv_dir_t dir = lv_indev_get_gesture_dir(indev);
  lv_dir_t allowed = pageSwipeDirections[currentPage];
  int target = -1;
  // A flick to the left reveals the page to the right, as Glide does.
  if (dir == LV_DIR_LEFT && (allowed & LV_DIR_RIGHT)) target = currentPage + 1;
  if (dir == LV_DIR_RIGHT && (allowed & LV_DIR_LEFT)) target = currentPage - 1;
  if (target < 0 || target >= pageCount) return;
  // The flick is complete; do not let its release click whatever is under it.
  lv_indev_wait_release(indev);
  startPageTransition((uint8_t)target);
}

void configurePageStripDirections() {
  if (!pageStrip) return;
  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) {
    lv_dir_t direction = LV_DIR_NONE;
    if (i < pageCount) {
      if (i > 0) direction = (lv_dir_t)(direction | LV_DIR_LEFT);
      if (i + 1 < pageCount) direction = (lv_dir_t)(direction | LV_DIR_RIGHT);
      if (i == 0 && settingsView != SETTINGS_HOME) direction = LV_DIR_NONE;
    }
    // Every style but Glide moves on a flick, not under the finger: the strip
    // must not scroll, or LVGL never reports the gesture. The directions a
    // flick may go are kept for pageStripGestureEvent().
    pageSwipeDirections[i] = direction;
    if (pageSwipeStyle != PAGE_SWIPE_GLIDE) direction = LV_DIR_NONE;
    reinterpret_cast<lv_tileview_tile_t *>(pageUi[i].tile)->dir = direction;
  }
  lv_obj_t *activeTile = lv_tileview_get_tile_act(pageStrip);
  if (activeTile) {
    lv_obj_set_scroll_dir(pageStrip,
      reinterpret_cast<lv_tileview_tile_t *>(activeTile)->dir);
  }
}

void requestPageStripRebuild() {
  pageStripRebuildPending = true;
}

void pageStripEvent(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED || pageStripRendering) return;
  lv_obj_t *activeTile = lv_tileview_get_tile_act(pageStrip);
  for (uint8_t i = 0; i < pageCount; i++) {
    if (pageUi[i].tile == activeTile) {
      pageStripPendingPage = i;
      pageStripChangePending = true;
      return;
    }
  }
}

void servicePageStripChange() {
  if (!pageStripChangePending || touchWasDown || lvTouchDown || pageTransitionActive ||
      (pageStrip && lv_obj_is_scrolling(pageStrip))) return;
  pageStripChangePending = false;
  uint8_t previous = currentPage;
  uint8_t target = min(pageStripPendingPage, (uint8_t)(pageCount - 1));

  if (pages[previous].kind == PAGE_DEVICE && target != previous) {
    activeDevice = -1;
    rebuildPages();
    target = min(deviceReturnPage, (uint8_t)(pageCount - 1));
    currentPage = target;
    renderAllPageSlots();
  } else {
    if (pages[previous].kind == PAGE_REMOTE_SETTINGS && target != previous) {
      // Swiping away from Settings to a different top-level page skips all
      // the "leaving" cleanup backToSettings() normally does, and leaves
      // settingsView pointing at whatever sub-view was showing (e.g. the
      // QR page). openSettingsView() only runs its entering-page side
      // effects (starting the setup AP, connecting to a saved network,
      // etc.) on a genuine settingsView transition, so coming straight back
      // to that exact same sub-view later - e.g. the Activities page's
      // "Open WebConfig" button - silently skipped all of that and just
      // rendered a stale "Connecting..." state with no AP and no QR code.
      backToSettings(nullptr);
    }
    currentPage = target;
    bindPageUi(currentPage);
    /*
      Nothing re-renders on this path - the destination tile was drawn long
      ago and the swipe simply revealed it. Before 5.80 that was enough,
      because each tile carried its own title bar; with one shared bar the
      name has to be moved here or it keeps the last rendered page's title
      (starting an activity, then swiping home, left "Chromecast" showing).
      It arrives from the side the new page came from.
    */
    topBarTitleSlideDirection = target >= previous ? 1 : -1;
    applyTopBarForBoundPage();
    configurePageStripDirections();
    drawDots();   // the new page may show or hide the bar
  }
  if (pages[currentPage].kind == PAGE_REMOTE_SETTINGS) serviceSettingsBatteryCard(millis(), true);
  applyBluetoothState();
  lastWakeMs = millis();
}
