#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_instance.h"

uint8_t widgetInstancesNeeded(uint8_t kind, uint8_t custom);
uint8_t buildWidgetContents(lv_obj_t *card, uint8_t kind, uint8_t custom, int width,
                            int height, bool expanded, bool slim,
                            WidgetInstance *instances, uint8_t capacity);
