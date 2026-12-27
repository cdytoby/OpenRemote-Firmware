#pragma once

#include <Arduino.h>
#include <lvgl.h>

void clearAutoHideWidgets();
void registerAutoHideWidget(lv_obj_t *card, int height, int pitch);
void captureAutoHideLayout();
void updateAutoHideWidgets();
