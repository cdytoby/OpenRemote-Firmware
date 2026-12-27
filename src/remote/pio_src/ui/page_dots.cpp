#include "ui/page_dots.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/runtime_pages.h"
#include "ui/basic_controls.h"
#include "ui/brightness_panel.h"
#include "ui/device_picker.h"
#include "ui/page_strip.h"
#include "ui/settings/settings_navigation.h"

static const int PAGE_DOT_SIZE = 8;
lv_obj_t *pageDotsBar = nullptr;
lv_obj_t *pageDotsActive = nullptr;

void positionPageDotsActive() {
  if (!pageDotsActive || !lv_obj_is_valid(pageDotsActive) || !pageStrip) return;
  float position = (float)lv_obj_get_scroll_x(pageStrip) / (float)LCD_W;
  if (position < 0.0f) position = 0.0f;
  if (pageCount > 0 && position > (float)(pageCount - 1)) position = (float)(pageCount - 1);
  lv_obj_set_x(pageDotsActive, PAGE_DOT_INSET + (int)roundf(position * PAGE_DOT_PITCH));
}

void drawDots() {
  if (!pageDotsBar) return;
  // Settings sub-pages use the whole screen, and the brightness panel's wash
  // would otherwise have the dots sitting bright on top of it.
  bool hide = pageCount < 2 ||
              (currentPage == 0 && settingsView != SETTINGS_HOME) ||
              brightnessOverlay != nullptr || deviceModal != nullptr;
  if (hide) {
    lv_obj_add_flag(pageDotsBar, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(pageDotsBar, LV_OBJ_FLAG_HIDDEN);
  pageDotsActive = nullptr;   // deleted by the clean below
  lv_obj_clean(pageDotsBar);

  // The same small dark pill in both menu styles.
  lv_obj_set_style_bg_color(pageDotsBar, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pageDotsBar, (lv_opa_t)150, 0);
  lv_obj_set_style_radius(pageDotsBar, LV_RADIUS_CIRCLE, 0);

  for (uint8_t i = 0; i < pageCount; i++) {
    lv_obj_t *dot = lv_obj_create(pageDotsBar);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, PAGE_DOT_SIZE, PAGE_DOT_SIZE);
    lv_obj_set_pos(dot, PAGE_DOT_INSET + i * PAGE_DOT_PITCH, PAGE_DOT_INSET);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lvRgb(125, 125, 135), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_50, 0);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
  }
  pageDotsActive = lv_obj_create(pageDotsBar);
  lv_obj_remove_style_all(pageDotsActive);
  lv_obj_set_size(pageDotsActive, PAGE_DOT_SIZE, PAGE_DOT_SIZE);
  lv_obj_set_y(pageDotsActive, PAGE_DOT_INSET);
  lv_obj_set_style_radius(pageDotsActive, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(pageDotsActive, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(pageDotsActive, LV_OPA_90, 0);
  lv_obj_clear_flag(pageDotsActive, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_set_size(pageDotsBar, (pageCount - 1) * PAGE_DOT_PITCH + PAGE_DOT_SIZE + 2 * PAGE_DOT_INSET,
                  PAGE_DOT_SIZE + 2 * PAGE_DOT_INSET);
  lv_obj_align(pageDotsBar, LV_ALIGN_BOTTOM_MID, 0, -3);
  lv_obj_move_foreground(pageDotsBar);
  positionPageDotsActive();
}
