#pragma once

#include <Arduino.h>
#include <lvgl.h>

const lv_font_t *fontForSize(uint8_t size);
lv_color_t lvRgb(uint8_t r, uint8_t g, uint8_t b);
lv_color_t textPrimary();
void stylePanel(lv_obj_t *obj, lv_color_t bg, lv_color_t border, lv_opa_t opa = LV_OPA_COVER);
lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, int x, int y,
                    const lv_font_t *font, lv_color_t colour);
lv_obj_t *makeButton(lv_obj_t *parent, const char *text, int x, int y, int w, int h, lv_color_t bg);
