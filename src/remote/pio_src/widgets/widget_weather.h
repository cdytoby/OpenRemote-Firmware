#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_instance.h"

void buildWidgetWeatherFace(WidgetInstance &instance, lv_obj_t *parent,
                            int width, int height, bool expanded);
