#include "ui/touch_diagnostics.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "settings/user_settings.h"

lv_obj_t *touchDiagnosticLabel = nullptr;

lv_obj_t *touchDot = nullptr;
lv_obj_t *touchReticleTicks[4] = {nullptr, nullptr, nullptr, nullptr};
TouchTrailPoint touchTrail[TOUCH_TRAIL_POINT_COUNT] = {};
static uint8_t nextTouchTrailPoint = 0;
static unsigned long lastTouchTrailPointMs = 0;
unsigned long lastTouchDiagnosticLogMs = 0;  // Diagnostic only (3.24)
unsigned long touchDiagnosticHoldUntilMs = 0;

static void addTouchTrailPoint(uint16_t x, uint16_t y, unsigned long now, bool force = false) {
  if (!debugTouchEnabled || (!force && now - lastTouchTrailPointMs < 70UL)) return;
  TouchTrailPoint &point = touchTrail[nextTouchTrailPoint];
  nextTouchTrailPoint = (nextTouchTrailPoint + 1) % TOUCH_TRAIL_POINT_COUNT;
  if (!point.dot || !lv_obj_is_valid(point.dot)) return;
  point.createdMs = now;
  point.active = true;
  lastTouchTrailPointMs = now;
  lv_obj_set_pos(point.dot, constrain((int)x - 3, 0, LCD_W - 6),
                 constrain((int)y - 3, 0, LCD_H - 6));
  lv_obj_set_style_bg_opa(point.dot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(point.dot, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(point.dot);
}

void showLiveTouchDiagnostic(uint16_t x, uint16_t y, unsigned long now) {
  if (!debugTouchEnabled) return;
  if (touchDot) {
    lv_obj_clear_flag(touchDot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(touchDot, constrain((int)x - 22, 0, LCD_W - 44),
                   constrain((int)y - 22, 0, LCD_H - 44));
    lv_obj_move_foreground(touchDot);
  }
  if (touchDiagnosticLabel) {
    char coordinates[18];
    snprintf(coordinates, sizeof(coordinates), "T %u,%u", x, y);
    lv_label_set_text(touchDiagnosticLabel, coordinates);
    lv_obj_set_style_text_color(touchDiagnosticLabel, lv_color_hex(0xFF3C45), 0);
    lv_obj_clear_flag(touchDiagnosticLabel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(touchDiagnosticLabel);
  }
  touchDiagnosticHoldUntilMs = 0;
  addTouchTrailPoint(x, y, now);
}

void holdReleasedTouchDiagnostic(uint16_t x, uint16_t y, unsigned long now) {
  if (!debugTouchEnabled) return;
  if (touchDot) lv_obj_add_flag(touchDot, LV_OBJ_FLAG_HIDDEN);
  addTouchTrailPoint(x, y, now, true);
  if (touchDiagnosticLabel) {
    char coordinates[18];
    snprintf(coordinates, sizeof(coordinates), "T %u,%u", x, y);
    lv_label_set_text(touchDiagnosticLabel, coordinates);
    lv_obj_set_style_text_color(touchDiagnosticLabel, lv_color_hex(0xFF9D2E), 0);
    lv_obj_clear_flag(touchDiagnosticLabel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(touchDiagnosticLabel);
  }
  touchDiagnosticHoldUntilMs = now + 5000UL;
}
