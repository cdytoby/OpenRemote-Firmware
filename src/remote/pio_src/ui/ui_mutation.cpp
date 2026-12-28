#include "ui/ui_mutation.h"

#include <Arduino.h>
#include <lvgl.h>

#include "input/touch_input.h"
#include "ui/page_strip.h"

static uint8_t uiMutationDepth = 0;

void beginUiMutation() {
  if (uiMutationDepth++ > 0) return;
  pageStripRendering = true;
  if (touchInputDevice) lv_indev_reset(touchInputDevice, nullptr);
  lvTouchDown = false;
  touchWasDown = false;
  touchPendingConfirmCount = 0;
  touchQuarantineActive = true;
  touchQuarantineStartedMs = millis();
  touchAcceptAfterMs = millis() + 80UL;
  touchReleasedSinceMs = 0;
}

void endUiMutation() {
  if (uiMutationDepth == 0 || --uiMutationDepth > 0) return;
  if (touchInputDevice) lv_indev_reset(touchInputDevice, nullptr);
  lvTouchDown = false;
  touchWasDown = false;
  touchPendingConfirmCount = 0;
  touchQuarantineActive = true;
  touchQuarantineStartedMs = millis();
  touchAcceptAfterMs = millis() + 80UL;
  touchReleasedSinceMs = 0;
  pageStripRendering = false;
}
