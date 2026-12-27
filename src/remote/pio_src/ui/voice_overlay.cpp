#include "ui/voice_overlay.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_hid.h"
#include "display/lcd_panel.h"
#include "ui/basic_controls.h"

static lv_obj_t *physicalVoiceOverlay = nullptr;
static lv_obj_t *physicalVoicePulse = nullptr;
static bool physicalVoiceOverlayVisible = false;
unsigned long physicalVoiceOverlayShowAfterMs = 0;

static void physicalVoicePulseAnimation(void *target, int32_t size) {
  lv_obj_t *pulse = static_cast<lv_obj_t *>(target);
  if (!pulse || !physicalVoiceOverlay) return;
  lv_obj_set_size(pulse, size, size);
  lv_obj_align(pulse, LV_ALIGN_CENTER, 0, -16);
  lv_obj_set_style_border_opa(
    pulse, static_cast<lv_opa_t>(LV_OPA_80 - ((size - 88) * 56 / 70)), 0);
}

void createPhysicalVoiceOverlay() {
  if (physicalVoiceOverlay) return;

  physicalVoiceOverlay = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(physicalVoiceOverlay, 0, 0);
  lv_obj_set_size(physicalVoiceOverlay, LCD_W, LCD_H);
  lv_obj_clear_flag(physicalVoiceOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(physicalVoiceOverlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(physicalVoiceOverlay, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(physicalVoiceOverlay, LV_OPA_80, 0);
  lv_obj_set_style_border_width(physicalVoiceOverlay, 0, 0);
  lv_obj_set_style_radius(physicalVoiceOverlay, 0, 0);
  lv_obj_set_style_pad_all(physicalVoiceOverlay, 0, 0);

  physicalVoicePulse = lv_obj_create(physicalVoiceOverlay);
  lv_obj_set_size(physicalVoicePulse, 88, 88);
  lv_obj_align(physicalVoicePulse, LV_ALIGN_CENTER, 0, -16);
  lv_obj_clear_flag(physicalVoicePulse, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(physicalVoicePulse, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(physicalVoicePulse, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(physicalVoicePulse, lvRgb(45, 143, 255), 0);
  lv_obj_set_style_border_width(physicalVoicePulse, 4, 0);
  lv_obj_set_style_border_opa(physicalVoicePulse, LV_OPA_80, 0);
  lv_obj_set_style_radius(physicalVoicePulse, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_pad_all(physicalVoicePulse, 0, 0);

  lv_obj_t *micBody = lv_obj_create(physicalVoiceOverlay);
  lv_obj_set_size(micBody, 46, 72);
  lv_obj_align(micBody, LV_ALIGN_CENTER, 0, -24);
  lv_obj_clear_flag(micBody, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(micBody, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(micBody, lvRgb(45, 143, 255), 0);
  lv_obj_set_style_bg_opa(micBody, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(micBody, 0, 0);
  lv_obj_set_style_radius(micBody, 23, 0);
  lv_obj_set_style_pad_all(micBody, 0, 0);

  lv_obj_t *micStem = lv_obj_create(physicalVoiceOverlay);
  lv_obj_set_size(micStem, 8, 27);
  lv_obj_align(micStem, LV_ALIGN_CENTER, 0, 25);
  lv_obj_clear_flag(micStem, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(micStem, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(micStem, lvRgb(45, 143, 255), 0);
  lv_obj_set_style_bg_opa(micStem, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(micStem, 0, 0);
  lv_obj_set_style_radius(micStem, 4, 0);
  lv_obj_set_style_pad_all(micStem, 0, 0);

  lv_obj_t *micBase = lv_obj_create(physicalVoiceOverlay);
  lv_obj_set_size(micBase, 58, 8);
  lv_obj_align(micBase, LV_ALIGN_CENTER, 0, 38);
  lv_obj_clear_flag(micBase, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(micBase, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(micBase, lvRgb(45, 143, 255), 0);
  lv_obj_set_style_bg_opa(micBase, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(micBase, 0, 0);
  lv_obj_set_style_radius(micBase, 4, 0);
  lv_obj_set_style_pad_all(micBase, 0, 0);

  lv_obj_t *title = makeLabel(physicalVoiceOverlay, "LISTENING", 0, 0,
                              &lv_font_montserrat_20, textPrimary());
  lv_obj_align(title, LV_ALIGN_CENTER, 0, 78);
  lv_obj_t *hint = makeLabel(physicalVoiceOverlay, "Release button to search", 0, 0,
                             &lv_font_montserrat_10, lvRgb(135, 195, 255));
  lv_obj_align(hint, LV_ALIGN_CENTER, 0, 105);
  lv_obj_add_flag(physicalVoiceOverlay, LV_OBJ_FLAG_HIDDEN);
}

static void showPhysicalVoiceOverlay() {
  createPhysicalVoiceOverlay();
  if (!physicalVoiceOverlay || physicalVoiceOverlayVisible) return;
  lv_obj_clear_flag(physicalVoiceOverlay, LV_OBJ_FLAG_HIDDEN);
  physicalVoiceOverlayVisible = true;
}

static void hidePhysicalVoiceOverlay() {
  if (!physicalVoiceOverlay || !physicalVoiceOverlayVisible) return;
  lv_obj_add_flag(physicalVoiceOverlay, LV_OBJ_FLAG_HIDDEN);
  physicalVoiceOverlayVisible = false;
}

void servicePhysicalVoiceOverlay() {
  bool physicalVoiceHeld = heldVoiceSearchCommand &&
                           !heldVoiceSearchFromTouch &&
                           heldVoiceSearchPhysicalKey;
  unsigned long now = millis();
  if (!physicalVoiceHeld) {
    physicalVoiceOverlayShowAfterMs = 0;
    hidePhysicalVoiceOverlay();
    return;
  }
  if ((int32_t)(now - physicalVoiceOverlayShowAfterMs) < 0) return;
  showPhysicalVoiceOverlay();
  if (!physicalVoicePulse) return;
  uint16_t phase = (now / 6U) % 140U;
  int32_t pulseSize = phase <= 70U ? 88 + phase : 158 - (phase - 70U);
  physicalVoicePulseAnimation(physicalVoicePulse, pulseSize);
}
