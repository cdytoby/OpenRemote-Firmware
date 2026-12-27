#pragma once

#include <Arduino.h>
#include <lvgl.h>

lv_color_t widgetMutedColour();
void setWidgetLabelText(lv_obj_t *label, const char *text);
lv_obj_t *makeWidgetLabel(lv_obj_t *parent, const char *text, int x, int y,
                          const lv_font_t *font, lv_color_t colour, int width = 0,
                          lv_text_align_t align = LV_TEXT_ALIGN_LEFT);
lv_obj_t *makeWidgetStatisticLabel(lv_obj_t *parent, const lv_font_t *font, int width,
                                   lv_color_t colour,
                                   lv_text_align_t align = LV_TEXT_ALIGN_CENTER);
void formatWidgetClock(char *out, size_t size, uint32_t seconds, bool negative);
float widgetDisplayTemperature(float celsius);
const char *widgetTemperatureUnit();
