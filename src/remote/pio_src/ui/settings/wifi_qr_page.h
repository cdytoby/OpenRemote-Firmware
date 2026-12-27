#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *setupApStatusLabel;
extern unsigned long nextSetupApStatusRefreshMs;

void refreshSetupApStatusLabel();
void renderWifiQrPage();
