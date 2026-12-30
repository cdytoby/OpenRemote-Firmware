#include "input/touch_input.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "input/touch_controller.h"
#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/brightness_panel.h"
#include "ui/page_strip.h"
#include "ui/page_transition.h"
#include "ui/page_ui.h"
#include "ui/physical_nav.h"
#include "ui/settings/settings_navigation.h"
#include "ui/touch_diagnostics.h"

bool touchWasDown = false;
bool lvTouchDown = false;
lv_indev_t *touchInputDevice = nullptr;
static uint16_t touchStartX = 0;
static uint16_t touchStartY = 0;
static uint16_t touchLastX = 0;
static uint16_t touchLastY = 0;
uint8_t touchPendingConfirmCount = 0;
static uint16_t touchPendingX = 0;
static uint16_t touchPendingY = 0;

unsigned long touchAcceptAfterMs = 0;
unsigned long touchReleasedSinceMs = 0;
unsigned long touchQuarantineStartedMs = 0;
bool touchQuarantineActive = true;

static void readTouchState(lv_indev_data_t *data) {
  uint16_t x = 0;
  uint16_t y = 0;
  unsigned long now = millis();

  if (physicalNavTouchLocked) {
    data->state = LV_INDEV_STATE_REL;
    lvTouchDown = false;
    touchWasDown = false;
    touchPendingConfirmCount = 0;
    return;
  }

  if (pageStripRendering) {
    data->state = LV_INDEV_STATE_REL;
    lvTouchDown = false;
    touchWasDown = false;
    touchPendingConfirmCount = 0;
    return;
  }

  if (touchQuarantineActive) {
    uint16_t ignoredX = 0;
    uint16_t ignoredY = 0;
    TouchSampleStatus status = touchFound
      ? readTouchSample(ignoredX, ignoredY) : TOUCH_SAMPLE_RELEASED;
    if (status == TOUCH_SAMPLE_RELEASED) {
      if (!touchReleasedSinceMs) touchReleasedSinceMs = now;
      if ((int32_t)(now - touchAcceptAfterMs) >= 0 &&
          (uint32_t)(now - touchReleasedSinceMs) >= 120UL) {
        touchQuarantineActive = false;
        touchReleasedSinceMs = 0;
        Serial.println("Touch: stable release accepted");
      }
    } else {
      touchReleasedSinceMs = 0;
    }
    // A PRESSED or INVALID read above resets the wait indefinitely, which can
    // leave the quarantine stuck forever if the bus is noisy (e.g. right after
    // a light-sleep wake) or a finger is already down when it starts. Force a
    // clear after a bounded wait.
    //
    // This deliberately does NOT call recoverTouchControllerPower() any more.
    // That function reconfigures the FT5x06's power-mode/scan-timeout
    // registers (0xA5/0xA4) - firmware 1.98, which never wrote a single
    // register to this chip at any point in its life (boot, sleep, wake, or
    // otherwise), had no phantom-touch problem at all, while every version
    // that actively configures those registers has had some degree of it -
    // including a documented case of the wrong power mode causing stale
    // coordinate replay. Leaving the chip's own register state alone,
    // exactly as 1.98 did, is the experiment: if phantom touches persist
    // unchanged, the cause is elsewhere (electrical noise, redraw-triggered
    // interference) rather than this chip's configured mode.
    if (touchQuarantineActive &&
        (uint32_t)(now - touchQuarantineStartedMs) >= 2000UL) {
      Serial.println("Touch: quarantine timeout, forcing clear (no chip reset)");
      touchQuarantineActive = false;
      touchReleasedSinceMs = 0;
    }
    data->state = LV_INDEV_STATE_REL;
    lvTouchDown = false;
    touchWasDown = false;
    touchPendingConfirmCount = 0;
    return;
  }

  if (touchFound && readTouch(x, y)) {
    if (!touchWasDown && displayModuleChoice == 0) {
      // Adafruit panel only: a single spurious sample with otherwise-valid,
      // in-range coordinates is the signature of electrical/capacitive
      // noise (worst right after a sleep/wake power transition) on this
      // panel, not a real finger, which stays down for many consecutive
      // poll cycles. Require one confirming read at a similar position
      // before treating this as a genuine new touch-down - costs one poll
      // cycle of latency, which is why it's skipped entirely on BuyDisplay
      // below (no ghost-touch symptom there to guard against).
      if (touchPendingConfirmCount == 0 ||
          abs((int)x - (int)touchPendingX) > 12 ||
          abs((int)y - (int)touchPendingY) > 12) {
        touchPendingConfirmCount = 1;
        touchPendingX = x;
        touchPendingY = y;
        data->state = LV_INDEV_STATE_REL;
        lvTouchDown = false;
        return;
      }
      touchPendingConfirmCount = 0;
    }
    data->state = LV_INDEV_STATE_PR;
    lvTouchDown = true;
    data->point.x = x;
    data->point.y = y;
    bool touchMoved = !touchWasDown ||
      abs((int)x - (int)touchLastX) > 1 ||
      abs((int)y - (int)touchLastY) > 1;
    if (!touchWasDown) {
      touchWasDown = true;
      touchStartX = x;
      touchStartY = y;
      pageFlickHandled = false;
    }
    touchLastX = x;
    touchLastY = y;

    // Page flick for every swipe style but Glide (5.94). From the raw points,
    // not LV_EVENT_GESTURE: LVGL withholds the gesture whenever a scrollable
    // ancestor owns the touch, which is every device page.
    if (pageSwipeStyle != PAGE_SWIPE_GLIDE && !pageFlickHandled &&
        !pageTransitionActive && currentPage < pageCount &&
        currentPage < PAGE_SLOT_COUNT) {
      int dx = (int)x - (int)touchStartX;
      int dy = abs((int)y - (int)touchStartY);
      if (abs(dx) >= 50 && dy < 35 && abs(dx) > 2 * dy) {
        bool onControl = touchStartedOnSidewaysControl();
        lv_dir_t allowed = pageSwipeDirections[currentPage];
        // A finger moving left reveals the page to the right, as Glide does.
        int8_t step = dx < 0 ? 1 : -1;
        bool permitted = step > 0 ? (allowed & LV_DIR_RIGHT) : (allowed & LV_DIR_LEFT);
        pageFlickHandled = true;   // decided once per press, either way
        if (!onControl && permitted) {
          pageFlickPending = step;
          if (touchInputDevice) lv_indev_wait_release(touchInputDevice);
        }
      }
    }

    if (brightnessOverlay) brightnessLastActivityMs = millis();
    // Diagnostic only (3.24) - addTouchTrailPoint()'s trail dots are
    // throttled to one every 70ms for the visual overlay, which makes the
    // dot spacing useless for judging real read cadence during a fast
    // slide. This logs every accepted sample, unthrottled, so the actual
    // gap between raw touch reads can be measured directly against a
    // reported "click, hold, slide" symptom.
    if (debugTouchEnabled) {
      Serial.printf("Touch: PR %u,%u @ %lums (dt=%ldms)\n", x, y, now,
                    (long)(now - lastTouchDiagnosticLogMs));
      lastTouchDiagnosticLogMs = now;
    }
    showLiveTouchDiagnostic(x, y, now);
    if (touchMoved) lastWakeMs = millis();
  } else {
    touchPendingConfirmCount = 0;
    data->state = LV_INDEV_STATE_REL;
    lvTouchDown = false;
    if (touchWasDown) {
      // Diagnostic only (3.24) - see the matching PR log above.
      if (debugTouchEnabled) {
        Serial.printf("Touch: REL @ %lums (dt=%ldms)\n", now,
                      (long)(now - lastTouchDiagnosticLogMs));
        lastTouchDiagnosticLogMs = now;
      }
      holdReleasedTouchDiagnostic(touchLastX, touchLastY, now);
      touchWasDown = false;
      // A left-to-right swipe anywhere in a nested Settings view does exactly
      // what the back button does. This can't be done with LV_EVENT_GESTURE:
      // LVGL assigns any scrollable ancestor (e.g. content on pages like
      // Display) as the touch's scroll target as soon as it's scrollable at
      // all, regardless of whether the drag direction matches, which starves
      // gesture detection entirely for those pages. Checking the raw
      // touch-down/touch-up points directly sidesteps that.
      if (pages[currentPage].kind == PAGE_REMOTE_SETTINGS && settingsView != SETTINGS_HOME &&
          !touchStartedOnSidewaysControl()) {
        int dx = (int)touchLastX - (int)touchStartX;
        int dy = abs((int)touchLastY - (int)touchStartY);
        if (dx > 60 && dy < 40) backToSettings(nullptr);
      }
    }
    if (touchDot && !debugTouchEnabled) lv_obj_add_flag(touchDot, LV_OBJ_FLAG_HIDDEN);
  }
}

bool touchHeldLongEnough() {
  return !touchMinHoldMs || !touchInputDevice ||
    lv_tick_elaps(touchInputDevice->proc.pr_timestamp) >= touchMinHoldMs;
}

// Called when the finger is up, before LVGL turns that into a click. Waiting for
// a release makes LVGL end the press with PRESS_LOST instead, so no button,
// switch or list acts on it. Swipes and scrolling are not clicks, and a slider
// is dragged: a quick drag has to keep its value.
static void ignoreShortPress() {
  if (!touchInputDevice || touchHeldLongEnough()) return;
  const _lv_indev_proc_t &press = touchInputDevice->proc;
  lv_obj_t *pressed = press.types.pointer.act_obj;
  if (!pressed || press.types.pointer.scroll_obj || press.wait_until_release ||
      lv_obj_check_type(pressed, &lv_slider_class)) return;
  Serial.printf("Touch: press of %lu ms ignored, the minimum is %u ms\n",
                (unsigned long)lv_tick_elaps(press.pr_timestamp), (unsigned)touchMinHoldMs);
  lv_indev_wait_release(touchInputDevice);
}

void lvTouchRead(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  // The maximum touch time: tiles and activities act on LVGL's short click,
  // which it does not send after a long press.
  drv->long_press_time = touchMaxHoldMs ? touchMaxHoldMs : UINT16_MAX;
  readTouchState(data);
  if (data->state == LV_INDEV_STATE_REL) ignoreShortPress();
}
