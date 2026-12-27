#include "ui/brightness_panel.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/backlight.h"
#include "display/lcd_panel.h"
#include "power/battery_gauge.h"
#include "power/display_sleep.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/page_dots.h"
#include "ui/page_ui.h"
#include "ui/settings/switch_slider_styles.h"
#include "ui/status_bar.h"
#include "widgets/weather_glyph.h"

lv_obj_t *brightnessOverlay = nullptr;

lv_obj_t *brightnessPanel = nullptr;
lv_obj_t *brightnessBatteryLabel = nullptr;
lv_obj_t *brightnessBatteryUnderline = nullptr;   // in the status pill, like the label
static lv_obj_t *brightnessValueLabel = nullptr;         // in the panel's readout tile

unsigned long brightnessLastActivityMs = 0;

static void brightnessEvent(lv_event_t *e) {
  brightness = lv_slider_get_value(lv_event_get_target(e));
  applyBrightness();
  if (brightnessValueLabel && lv_obj_is_valid(brightnessValueLabel)) {
    char text[8];
    snprintf(text, sizeof(text), "%d%%", (int)brightness);
    lv_label_set_text(brightnessValueLabel, text);
  }
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
    saveSettings();
  }
  lastWakeMs = millis();
  brightnessLastActivityMs = millis();
}

void closeBrightnessPanel() {
  brightnessValueLabel = nullptr;   // a child of the overlay, deleted with it
  if (brightnessBatteryUnderline) {
    if (lv_obj_is_valid(brightnessBatteryUnderline)) lv_obj_del(brightnessBatteryUnderline);
    brightnessBatteryUnderline = nullptr;
  }
  if (brightnessOverlay) {
    lv_obj_del(brightnessOverlay);
    brightnessOverlay = nullptr;
    brightnessPanel = nullptr;
  } else if (brightnessPanel) {
    lv_obj_del(brightnessPanel);
    brightnessPanel = nullptr;
  }
  if (brightnessBatteryLabel) {
    lv_obj_del(brightnessBatteryLabel);
    brightnessBatteryLabel = nullptr;
  }
  if (statusBattery) lv_obj_clear_flag(statusBattery, LV_OBJ_FLAG_HIDDEN);
  if (statusBatteryTerminal) lv_obj_clear_flag(statusBatteryTerminal, LV_OBJ_FLAG_HIDDEN);
  brightnessLastActivityMs = 0;
  drawDots();   // back once the panel has closed
}

static void brightnessScrimOpaAnim(void *obj, int32_t value) {
  lv_obj_set_style_bg_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void brightnessOverlayEvent(lv_event_t *e) {
  if (lv_event_get_target(e) == brightnessOverlay) closeBrightnessPanel();
}

void toggleBrightnessPanel() {
  if (brightnessOverlay || brightnessPanel) {
    closeBrightnessPanel();
    return;
  }

  // On uiRoot, not the page's own root (screenRoot): a full-screen widget is
  // a child of uiRoot drawn above every page, and it covered the panel (6.10).
  // Created last, so it is above that and the page alike.
  brightnessOverlay = lv_obj_create(uiRoot);
  lv_obj_remove_style_all(brightnessOverlay);
  lv_obj_set_pos(brightnessOverlay, 0, 0);
  lv_obj_set_size(brightnessOverlay, LCD_W, LCD_H);
  lv_obj_set_style_bg_opa(brightnessOverlay, LV_OPA_TRANSP, 0);

  // Washes the whole screen, title bar included, with white at 100 of 255
  // (about 40%) so the tile and slider stand off busy artwork. Kept light on
  // purpose: the page still has to show through, because it is what the
  // brightness is judged by. Created before the slider panel so it draws
  // beneath it, and not clickable, so a tap on it still reaches the overlay
  // and closes the panel. A flat fill with no radius or gradient, so fading
  // its opacity is a plain blend.
  lv_obj_t *scrim = lv_obj_create(brightnessOverlay);
  lv_obj_remove_style_all(scrim);
  lv_obj_set_pos(scrim, 0, 0);
  lv_obj_set_size(scrim, LCD_W, LCD_H);
  lv_obj_set_style_bg_color(scrim, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(scrim, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(scrim, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(scrim, LV_OBJ_FLAG_SCROLLABLE);
  lv_anim_t scrimIn;
  lv_anim_init(&scrimIn);
  lv_anim_set_var(&scrimIn, scrim);
  lv_anim_set_exec_cb(&scrimIn, brightnessScrimOpaAnim);
  lv_anim_set_values(&scrimIn, LV_OPA_TRANSP, 100);
  lv_anim_set_time(&scrimIn, 180);
  lv_anim_set_path_cb(&scrimIn, lv_anim_path_ease_out);
  lv_anim_start(&scrimIn);
  lv_obj_add_flag(brightnessOverlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(brightnessOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(brightnessOverlay, brightnessOverlayEvent, LV_EVENT_CLICKED, nullptr);

  brightnessPanel = lv_obj_create(brightnessOverlay);
  lv_obj_set_pos(brightnessPanel, 192, 40);
  lv_obj_set_size(brightnessPanel, 40, 244);
  stylePanel(brightnessPanel, lvRgb(18, 22, 30), lv_color_white(), (lv_opa_t)205);
  lv_obj_set_style_border_opa(brightnessPanel, LV_OPA_30, 0);
  lv_obj_clear_flag(brightnessPanel, LV_OBJ_FLAG_SCROLLABLE);

  if (statusBattery) lv_obj_add_flag(statusBattery, LV_OBJ_FLAG_HIDDEN);
  if (statusBatteryTerminal) lv_obj_add_flag(statusBatteryTerminal, LV_OBJ_FLAG_HIDDEN);
  float batteryPercent = readBatteryPercent();
  char batteryText[8];
  snprintf(batteryText, sizeof(batteryText), batteryPercent >= 0.0f ? "%d%%" : "--%%",
           batteryPercent >= 0.0f ? (int)roundf(batteryPercent) : 0);
  brightnessBatteryLabel = makeLabel(statusPill, batteryText,
                                     (clockEnabled ? 59 : 4) + statusPillExtraWidth(), 9,
                                     &lv_font_montserrat_10, textPrimary());
  lv_obj_set_width(brightnessBatteryLabel, 32);
  lv_obj_set_style_text_align(brightnessBatteryLabel, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *slider = lv_slider_create(brightnessPanel);
  lv_obj_set_size(slider, 14, 184);
  lv_obj_align(slider, LV_ALIGN_CENTER, 0, 8);
  lv_slider_set_range(slider, 0, 100);
  lv_slider_set_value(slider, brightness, LV_ANIM_OFF);
  styleModernSlider(slider, 5);
  lv_obj_add_event_cb(slider, brightnessEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(slider, brightnessEvent, LV_EVENT_RELEASED, nullptr);

  // A thin green rule under the percentage marks it as the battery reading.
  // Green whatever the level: it labels the number, it is not a warning.
  brightnessBatteryUnderline = lv_obj_create(statusPill);
  lv_obj_remove_style_all(brightnessBatteryUnderline);
  lv_obj_set_size(brightnessBatteryUnderline, 20, 2);
  lv_obj_set_pos(brightnessBatteryUnderline,
                 (clockEnabled ? 59 : 4) + 6 + statusPillExtraWidth(), 23);
  lv_obj_set_style_radius(brightnessBatteryUnderline, 1, 0);
  lv_obj_set_style_bg_color(brightnessBatteryUnderline, lvRgb(48, 209, 88), 0);
  lv_obj_set_style_bg_opa(brightnessBatteryUnderline, LV_OPA_COVER, 0);
  lv_obj_clear_flag(brightnessBatteryUnderline, LV_OBJ_FLAG_CLICKABLE);

  /*
    The readout tile: the brightness the slider is changing, beside the
    battery, in the middle of the screen. It is translucent and only as big as
    its contents on purpose - the page behind has to stay visible, because that
    is what someone judges the brightness by. Not clickable, so a tap on it
    closes the panel like a tap anywhere else outside the slider.
  */
  const int tileW = 164, tileH = 112, half = tileW / 2;
  const lv_color_t muted = lvRgb(155, 165, 180);
  lv_obj_t *tile = lv_obj_create(brightnessOverlay);
  lv_obj_remove_style_all(tile);
  lv_obj_set_size(tile, tileW, tileH);
  lv_obj_set_pos(tile, (192 - tileW) / 2, (LCD_H - tileH) / 2);
  // 190 of 255 (~75%). With the white wash behind it, busy page art no longer
  // competes with the numbers at this opacity, so it does not need to be solid.
  stylePanel(tile, lvRgb(18, 22, 30), lv_color_white(), (lv_opa_t)190);
  lv_obj_set_style_radius(tile, 20, 0);
  lv_obj_set_style_border_opa(tile, LV_OPA_30, 0);
  lv_obj_set_style_pad_all(tile, 0, 0);
  lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(tile, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t *divider = lv_obj_create(tile);
  lv_obj_remove_style_all(divider);
  lv_obj_set_size(divider, 1, tileH - 36);
  lv_obj_set_pos(divider, half, 18);
  lv_obj_set_style_bg_color(divider, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(divider, LV_OPA_20, 0);

  // Brightness on the right half, beside the slider that changes it: the
  // weather widget's sun, drawn from shapes.
  makeWeatherGlyph(tile, half + (half - 34) / 2, 14, 34, 0);
  char brightnessText[8];
  snprintf(brightnessText, sizeof(brightnessText), "%d%%", (int)brightness);
  brightnessValueLabel = makeLabel(tile, brightnessText, half, 54, &lv_font_montserrat_24, textPrimary());
  lv_obj_set_width(brightnessValueLabel, half);
  lv_obj_set_style_text_align(brightnessValueLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *brightnessCaption = makeLabel(tile, "Brightness", half, 86, &lv_font_montserrat_10, muted);
  lv_obj_set_width(brightnessCaption, half);
  lv_obj_set_style_text_align(brightnessCaption, LV_TEXT_ALIGN_CENTER, 0);

  // Battery on the left half: a rounded cell with its level filled in green,
  // and its cap.
  const int cellW = 34, cellH = 18, cellX = (half - cellW - 4) / 2, cellY = 22;
  lv_obj_t *cell = lv_obj_create(tile);
  lv_obj_remove_style_all(cell);
  lv_obj_set_size(cell, cellW, cellH);
  lv_obj_set_pos(cell, cellX, cellY);
  lv_obj_set_style_radius(cell, 5, 0);
  lv_obj_set_style_border_width(cell, 2, 0);
  lv_obj_set_style_border_color(cell, lv_color_white(), 0);
  lv_obj_set_style_border_opa(cell, LV_OPA_90, 0);
  lv_obj_set_style_bg_opa(cell, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *cellFill = lv_obj_create(cell);
  lv_obj_remove_style_all(cellFill);
  int fillW = batteryPercent >= 0.0f ? (int)((cellW - 8) * batteryPercent / 100.0f + 0.5f) : 0;
  lv_obj_set_size(cellFill, fillW < 3 ? 3 : fillW, cellH - 8);
  lv_obj_set_pos(cellFill, 2, 2);
  lv_obj_set_style_radius(cellFill, 2, 0);
  lv_obj_set_style_bg_color(cellFill, lvRgb(48, 209, 88), 0);
  lv_obj_set_style_bg_opa(cellFill, LV_OPA_COVER, 0);
  lv_obj_t *cellCap = lv_obj_create(tile);
  lv_obj_remove_style_all(cellCap);
  lv_obj_set_size(cellCap, 3, 8);
  lv_obj_set_pos(cellCap, cellX + cellW + 1, cellY + (cellH - 8) / 2);
  lv_obj_set_style_radius(cellCap, 1, 0);
  lv_obj_set_style_bg_color(cellCap, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(cellCap, LV_OPA_80, 0);
  lv_obj_t *batteryValue = makeLabel(tile, batteryText, 0, 54, &lv_font_montserrat_24, textPrimary());
  lv_obj_set_width(batteryValue, half);
  lv_obj_set_style_text_align(batteryValue, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *batteryCaption = makeLabel(tile, "Battery", 0, 86, &lv_font_montserrat_10, muted);
  lv_obj_set_width(batteryCaption, half);
  lv_obj_set_style_text_align(batteryCaption, LV_TEXT_ALIGN_CENTER, 0);

  brightnessLastActivityMs = millis();
  lv_obj_move_foreground(brightnessOverlay);
  drawDots();   // hidden while the panel's wash is up
}
