#pragma once

#include <lvgl.h>

// Retained for compatibility with older saved layouts. The live UI now uses
// LVGL's anti-aliased Montserrat fonts, matching the official OMOTE firmware.
LV_FONT_DECLARE(lv_font_montserrat_10);
LV_FONT_DECLARE(lv_font_montserrat_12);
LV_FONT_DECLARE(lv_font_montserrat_16);
LV_FONT_DECLARE(lv_font_montserrat_20);

// The built-in Montserrat faces carry ASCII only; the degree sign lives in
// the project's own font, which is why a temperature is drawn as a number in
// one font with the unit aligned beside it in another.
extern "C" {
  LV_FONT_DECLARE(lv_font_openremote_16);
  LV_FONT_DECLARE(lv_font_openremote_20);
  LV_FONT_DECLARE(lv_font_openremote_12);
}
