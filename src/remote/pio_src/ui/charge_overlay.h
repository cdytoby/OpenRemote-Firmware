#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *chargeOverlay;
extern bool chargeWakePending;
extern unsigned long chargeWakeStartedMs;
extern unsigned long chargeOverlayShownMs;
extern bool chargeOverlayWasSleeping;

void showChargeOverlay();
void serviceChargeOverlay(unsigned long now);
