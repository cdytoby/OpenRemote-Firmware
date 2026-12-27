#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *widgetExpandedOverlay;
extern bool widgetExpandedClosing;

void refreshExpandedWidgetInstances();
void dismissWidgetFullScreen();
void openWidgetFullScreen(lv_obj_t *sourceTile, uint8_t kind, uint8_t custom);
bool openLiveWidgetForUsb(uint8_t index);
