#include "ui/debug_overlay.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/display_flush.h"
#include "input/touch_input.h"
#include "power/display_sleep.h"
#include "sensors/accelerometer.h"
#include "settings/user_settings.h"
#include "ui/page_ui.h"
#include "ui/touch_diagnostics.h"

lv_obj_t *splitDiagnosticLabel = nullptr;
lv_obj_t *cpuRamDiagnosticLabel = nullptr;
lv_obj_t *accelerometerDiagnosticLabel = nullptr;
lv_obj_t *fpsDiagnosticLabel = nullptr;
static lv_obj_t *splitDiagnosticAnchor = nullptr;
static int16_t splitDiagnosticAnchorY = INT16_MAX;
static int16_t splitDiagnosticLastY = INT16_MIN;

static unsigned long nextDebugCpuRamRefreshMs = 0;
static unsigned long nextDebugAccelerometerRefreshMs = 0;
static unsigned long nextDebugFpsRefreshMs = 0;
static uint32_t debugLastDisplayFrameCount = 0;
static unsigned long debugLastFpsSampleMs = 0;

void resetSplitDiagnosticAnchor() {
  splitDiagnosticAnchor = nullptr;
  splitDiagnosticAnchorY = INT16_MAX;
  splitDiagnosticLastY = INT16_MIN;
}

void registerSplitDiagnosticAnchor(lv_obj_t *obj) {
  if (!obj) return;
  int16_t localY = lv_obj_get_y(obj);
  if (!splitDiagnosticAnchor || localY < splitDiagnosticAnchorY) {
    splitDiagnosticAnchor = obj;
    splitDiagnosticAnchorY = localY;
  }
}

void updateSplitDiagnostic() {
  if (!splitDiagnosticLabel || !lv_obj_is_valid(splitDiagnosticLabel)) return;
  if (!debugSplitEnabled) {
    lv_obj_add_flag(splitDiagnosticLabel, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(splitDiagnosticLabel, LV_OBJ_FLAG_HIDDEN);
  int16_t y = content ? lv_obj_get_y(content) - lv_obj_get_scroll_y(content) : 0;
  if (splitDiagnosticAnchor && lv_obj_is_valid(splitDiagnosticAnchor)) {
    lv_area_t coordinates;
    lv_obj_get_coords(splitDiagnosticAnchor, &coordinates);
    y = coordinates.y1;
  }
  y -= 4;
  if (y == splitDiagnosticLastY) return;
  splitDiagnosticLastY = y;
  char text[14];
  snprintf(text, sizeof(text), "S %d", y);
  lv_label_set_text(splitDiagnosticLabel, text);
}

static void setDebugObjectVisible(lv_obj_t *obj, bool visible) {
  if (!obj || !lv_obj_is_valid(obj)) return;
  if (visible) lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void refreshDebugOverlayVisibility() {
  setDebugObjectVisible(splitDiagnosticLabel, debugSplitEnabled);
  setDebugObjectVisible(cpuRamDiagnosticLabel, debugCpuRamEnabled);
  setDebugObjectVisible(accelerometerDiagnosticLabel, debugAccelerometerEnabled);
  setDebugObjectVisible(fpsDiagnosticLabel, debugFpsEnabled);
  setDebugObjectVisible(touchDiagnosticLabel, debugTouchEnabled &&
                        (lvTouchDown || (int32_t)(touchDiagnosticHoldUntilMs - millis()) > 0));
  setDebugObjectVisible(touchDot, debugTouchEnabled && lvTouchDown);
  if (!debugTouchEnabled) {
    touchDiagnosticHoldUntilMs = 0;
    for (TouchTrailPoint &point : touchTrail) {
      point.active = false;
      setDebugObjectVisible(point.dot, false);
    }
  }
  if (debugSplitEnabled) updateSplitDiagnostic();
}

static uint8_t debugCpuUsagePercent() {
  static uint32_t previousTotal = 0;
  static uint64_t previousIdle = 0;
  TaskStatus_t states[40];
  uint32_t total = 0;
  UBaseType_t count = uxTaskGetSystemState(states, 40, &total);
  uint64_t idle = 0;
  for (UBaseType_t i = 0; i < count; i++) {
    if (strncmp(states[i].pcTaskName, "IDLE", 4) == 0) idle += states[i].ulRunTimeCounter;
  }
  uint8_t usage = 0;
  if (previousTotal && total > previousTotal && idle >= previousIdle) {
    uint64_t available = (uint64_t)(total - previousTotal) * portNUM_PROCESSORS;
    uint64_t idleDelta = idle - previousIdle;
    usage = available ? (uint8_t)constrain(
      100 - (int)(idleDelta * 100ULL / available), 0, 100) : 0;
  }
  previousTotal = total;
  previousIdle = idle;
  return usage;
}

void serviceDebugOverlay(unsigned long now) {
  if (displaySleeping || !screenRoot) return;
  if (debugTouchEnabled) {
    for (TouchTrailPoint &point : touchTrail) {
      if (!point.active || !point.dot || !lv_obj_is_valid(point.dot)) continue;
      uint32_t age = now - point.createdMs;
      if (age >= 3000UL) {
        point.active = false;
        lv_obj_add_flag(point.dot, LV_OBJ_FLAG_HIDDEN);
        continue;
      }
      lv_opa_t opacity = (lv_opa_t)map(age, 0, 3000, LV_OPA_COVER, LV_OPA_10);
      lv_obj_set_style_bg_opa(point.dot, opacity, 0);
      lv_obj_move_foreground(point.dot);
    }
    if (!lvTouchDown && touchDiagnosticHoldUntilMs &&
        (int32_t)(now - touchDiagnosticHoldUntilMs) >= 0) {
      touchDiagnosticHoldUntilMs = 0;
      setDebugObjectVisible(touchDiagnosticLabel, false);
    }
  }
  if (debugCpuRamEnabled && (int32_t)(now - nextDebugCpuRamRefreshMs) >= 0) {
    nextDebugCpuRamRefreshMs = now + 1000UL;
    uint32_t total = ESP.getHeapSize();
    uint32_t freeBytes = ESP.getFreeHeap();
    uint32_t used = total > freeBytes ? total - freeBytes : 0;
    char text[36];
    snprintf(text, sizeof(text), "CPU %u%% RAM %lu/%luK",
             debugCpuUsagePercent(), (unsigned long)(used / 1024UL),
             (unsigned long)(freeBytes / 1024UL));
    lv_label_set_text(cpuRamDiagnosticLabel, text);
  }
  if (debugAccelerometerEnabled &&
      (int32_t)(now - nextDebugAccelerometerRefreshMs) >= 0) {
    nextDebugAccelerometerRefreshMs = now + 100UL;
    int16_t x = 0, y = 0, z = 0;
    char text[38];
    if (lis3dhReady && readLIS3DH(x, y, z)) {
      snprintf(text, sizeof(text), "ACC X%d Y%d Z%d", x, y, z);
    } else {
      strlcpy(text, "ACC unavailable", sizeof(text));
    }
    lv_label_set_text(accelerometerDiagnosticLabel, text);
  }
  if (debugFpsEnabled && (int32_t)(now - nextDebugFpsRefreshMs) >= 0) {
    if (!debugLastFpsSampleMs) debugLastFpsSampleMs = now;
    uint32_t elapsed = max(1UL, now - debugLastFpsSampleMs);
    uint32_t frames = debugDisplayFrameCount;
    uint32_t fps = (frames - debugLastDisplayFrameCount) * 1000UL / elapsed;
    char text[14];
    snprintf(text, sizeof(text), "FPS %lu", (unsigned long)fps);
    lv_label_set_text(fpsDiagnosticLabel, text);
    debugLastDisplayFrameCount = frames;
    debugLastFpsSampleMs = now;
    nextDebugFpsRefreshMs = now + 1000UL;
  }
  if (debugCpuRamEnabled) lv_obj_move_foreground(cpuRamDiagnosticLabel);
  if (debugAccelerometerEnabled) lv_obj_move_foreground(accelerometerDiagnosticLabel);
  if (debugFpsEnabled) lv_obj_move_foreground(fpsDiagnosticLabel);
  if (debugSplitEnabled) lv_obj_move_foreground(splitDiagnosticLabel);
  if (debugTouchEnabled &&
      (lvTouchDown || (int32_t)(touchDiagnosticHoldUntilMs - now) > 0)) {
    lv_obj_move_foreground(touchDiagnosticLabel);
  }
  if (debugTouchEnabled && lvTouchDown) lv_obj_move_foreground(touchDot);
}
