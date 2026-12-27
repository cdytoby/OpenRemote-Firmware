#include "ui/settings/switch_slider_styles.h"

#include <Arduino.h>
#include <lvgl.h>

#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/settings/stormy_rows.h"

// Shared dark-track / blue-fill / plain-white-knob look for every switch and
// slider in the Settings menu, replacing LVGL's stock default theme (which
// is where the previous blue-tinted knob came from - nothing had styled
// these parts at all before).
void styleModernSwitch(lv_obj_t *sw) {
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, lvRgb(60, 63, 70), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(60, 63, 70), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(45, 143, 255), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_pad_all(sw, 2, LV_PART_KNOB);
}

void styleModernSlider(lv_obj_t *sl, int knobPad) {
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sl, lvRgb(60, 63, 70), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lvRgb(45, 143, 255), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_color(sl, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_border_width(sl, 0, LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, knobPad, LV_PART_KNOB);
}

// Matches the real OpenRemote_2.0 settings screen, read directly from that
// project's source rather than invented: gui_settings.cpp sets each switch's
// off-track to 0x505050 and never touches the checked/indicator colour, so
// that colour is whatever LVGL's default theme was auto-initialised with -
// lv_hal_disp.c calls lv_theme_default_init() with lv_palette_main(LV_PALETTE_
// BLUE) (0x2196F3) as the primary colour. Knob stays plain white either way.
// Used only when Menu Style is "Omote" - styleModernSwitch/styleModernSlider
// above keep the OpenRemote-style controls' own accent unchanged.
void styleOmoteSwitch(lv_obj_t *sw) {
  // Stormy renders every settings page through the OMOTE layouts, so each
  // OMOTE helper hands off to its Stormy counterpart in that style.
  if (menuStyle == 0) { styleStormySwitch(sw); return; }
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, lvRgb(0x50, 0x50, 0x50), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(0x50, 0x50, 0x50), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(0x21, 0x96, 0xF3), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_pad_all(sw, 2, LV_PART_KNOB);
}

// Same source as styleOmoteSwitch: gui_settings.cpp's sliders set the track
// (LV_PART_MAIN) to lv_color_lighten(color_primary, 50) where color_primary
// is 0x303030, and leave the indicator/knob at the default theme's values
// (primary blue fill, white knob).
void styleOmoteSlider(lv_obj_t *sl, int knobPad) {
  if (menuStyle == 0) { styleStormySlider(sl); return; }
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sl, lv_color_lighten(lvRgb(0x30, 0x30, 0x30), 50), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lvRgb(0x21, 0x96, 0xF3), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_color(sl, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_border_width(sl, 0, LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, knobPad, LV_PART_KNOB);
}
