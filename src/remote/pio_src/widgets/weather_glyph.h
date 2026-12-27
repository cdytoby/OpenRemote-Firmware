#pragma once

#include <Arduino.h>
#include <lvgl.h>

lv_obj_t *glyphBar(lv_obj_t *parent, int x, int y, int w, int h, int radius,
                   lv_color_t colour);
void buildWeatherGlyph(lv_obj_t *box, int size, int code);
lv_obj_t *makeWeatherGlyph(lv_obj_t *parent, int x, int y, int size, int code);
