#include "ui/basic_controls.h"

#include <Arduino.h>
#include <lvgl.h>

const lv_font_t *fontForSize(uint8_t size) {
  if (size <= 10) return &lv_font_montserrat_10;
  if (size <= 12) return &lv_font_montserrat_12;
  if (size <= 14) return &lv_font_montserrat_14;
  if (size <= 16) return &lv_font_montserrat_16;
  if (size <= 18) return &lv_font_montserrat_18;
  if (size <= 20) return &lv_font_montserrat_20;
  if (size <= 22) return &lv_font_montserrat_22;
  return &lv_font_montserrat_24;
}

lv_color_t lvRgb(uint8_t r, uint8_t g, uint8_t b) {
  return lv_color_make(r, g, b);
}

lv_color_t textPrimary() {
  // The 1-bpp fonts have no blended edge pixels, so true white remains sharp.
  return lv_color_white();
}

void stylePanel(lv_obj_t *obj, lv_color_t bg, lv_color_t border, lv_opa_t opa) {
  lv_obj_set_style_bg_color(obj, bg, 0);
  lv_obj_set_style_bg_opa(obj, opa, 0);
  lv_obj_set_style_border_color(obj, border, 0);
  lv_obj_set_style_border_width(obj, 1, 0);
  lv_obj_set_style_radius(obj, 10, 0);
  lv_obj_set_style_pad_all(obj, 8, 0);
}

lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, int x, int y, const lv_font_t *font, lv_color_t colour) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, colour, 0);
  lv_obj_set_pos(label, x, y);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
  return label;
}

lv_obj_t *makeButton(lv_obj_t *parent, const char *text, int x, int y, int w, int h, lv_color_t bg) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_pos(btn, x, y);
  lv_obj_set_size(btn, w, h);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_color_filter_opa(btn, LV_OPA_TRANSP, LV_STATE_PRESSED);
  stylePanel(btn, bg, lvRgb(70, 95, 130), LV_OPA_COVER);
  lv_obj_t *label = lv_label_create(btn);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(label, textPrimary(), 0);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_center(label);
  return btn;
}
