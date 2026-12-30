#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern bool touchWasDown;
extern bool lvTouchDown;
extern lv_indev_t *touchInputDevice;
extern uint8_t touchPendingConfirmCount;
extern unsigned long touchAcceptAfterMs;
extern unsigned long touchReleasedSinceMs;
extern unsigned long touchQuarantineStartedMs;
extern bool touchQuarantineActive;

void lvTouchRead(lv_indev_drv_t *drv, lv_indev_data_t *data);
// Whether the current press has lasted for the minimum touch time. For actions
// that start while the finger is still down; clicks are checked in lvTouchRead().
bool touchHeldLongEnough();
