#include "ui/settings/omote_rows.h"

#include <Arduino.h>
#include <lvgl.h>

#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/physical_nav.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/stormy_rows.h"
#include "ui/settings/switch_slider_styles.h"

// ---------------------------------------------------------------------------
// OMOTE-style menu rendering: dark rounded card groups with thin dividers and
// chevron navigation rows, matching the reference photos. Selected via the
// Debug menu's "Menu Style" dropdown. Purely a visual variant - navigation
// (openSettingsView/backToSettings) and every setting's underlying behaviour
// are unchanged and shared with the OpenRemote-style renderers above.
// ---------------------------------------------------------------------------
lv_obj_t *makeOmoteCard(lv_obj_t *parent, int y, int height) {
  if (menuStyle == 0) return makeStormyCard(parent, y, height);
  lv_obj_t *card = lv_obj_create(parent);
  lv_obj_set_pos(card, 8, y);
  lv_obj_set_size(card, 224, height);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
  // 0x303030 and radius 8 are OpenRemote_2.0's actual values: guiBase.cpp's
  // color_primary and the LVGL default theme's RADIUS_DEFAULT for a small
  // (<=320px) display - not the 28,29,33 / 14px this used to invent.
  lv_obj_set_style_bg_color(card, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(card, 0, 0);
  lv_obj_set_style_radius(card, 8, 0);
  lv_obj_set_style_pad_all(card, 0, 0);
  return card;
}

// OpenRemote_2.0's real setting groups have no divider lines at all - each
// topic is one flat box. Kept here only because 1.0's Omote style packs
// several topics into one card with drill-down rows, a structure 2.0 doesn't
// have; retinted to sit correctly against the corrected 0x303030 card colour.
void makeOmoteDivider(lv_obj_t *card, int y) {
  if (menuStyle == 0) { makeStormyDivider(card, y); return; }
  lv_obj_t *line = lv_obj_create(card);
  lv_obj_remove_style_all(line);
  lv_obj_set_pos(line, 14, y);
  lv_obj_set_size(line, 196, 1);
  lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(line, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(line, lvRgb(0x42, 0x42, 0x42), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
}

// A single row inside an OMOTE-style card: title (+ optional sub-value) on
// the left, a switch OR a chevron on the right depending on which is passed.
lv_obj_t *makeOmoteRow(lv_obj_t *card, const char *name, const char *value, int y, int height,
                       bool *switchTarget, lv_event_cb_t clickCallback,
                       lv_obj_t **nameLabelOut, lv_obj_t **subLabelOut) {
  if (menuStyle == 0) {
    // OMOTE's sub-value is the Stormy subtitle; the label pointers still come
    // back for pages that update them live.
    return makeStormyRowEx(card, name, value, nullptr, y, height, switchTarget,
                           clickCallback, nameLabelOut, subLabelOut);
  }
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_pos(row, 0, y);
  lv_obj_set_size(row, 224, height);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
  if (clickCallback) {
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, clickCallback, LV_EVENT_CLICKED, nullptr);
  } else {
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
  }
  bool hasValue = value && value[0];
  lv_obj_t *nameLabel = makeLabel(row, name, 14, hasValue ? 6 : (height - 16) / 2,
                                  &lv_font_montserrat_14, textPrimary());
  if (nameLabelOut) *nameLabelOut = nameLabel;
  if (hasValue) {
    // OpenRemote_2.0 mutes secondary text via LV_OPA_60 on the same text
    // colour rather than a separate grey hex (e.g. its Wi-Fi "Not connected"
    // and backup status labels) - matched here instead of the old fixed
    // lvRgb(140,145,155).
    lv_obj_t *sub = makeLabel(row, value, 14, 27, &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(sub, LV_OPA_60, 0);
    lv_obj_set_width(sub, switchTarget ? 130 : 155);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    if (subLabelOut) *subLabelOut = sub;
  }
  if (switchTarget) {
    lv_obj_t *sw = lv_switch_create(row);
    // 40x22 matches every switch in OpenRemote_2.0's gui_settings.cpp
    // (lv_obj_set_size(toggle, 40, 22)), not the 38x22 this used to invent.
    lv_obj_set_size(sw, 40, 22);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -12, 0);
    styleOmoteSwitch(sw);
    if (*switchTarget) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, switchEvent, LV_EVENT_VALUE_CHANGED, switchTarget);
    addPhysicalNavFocusable(sw);
  } else if (clickCallback) {
    lv_obj_t *chevron = makeLabel(row, LV_SYMBOL_RIGHT, 200, height / 2 - 6, &lv_font_montserrat_12, lvRgb(110, 114, 122));
    lv_obj_set_style_text_opa(chevron, LV_OPA_70, 0);
    addPhysicalNavFocusable(row);
  }
  return row;
}

// Same row title as makeOmoteRow, but with a dropdown docked to the right
// instead of a switch/chevron - used for the Debug page's device pickers.
// Returns the (unconfigured) dropdown so the caller sets its own options,
// selection and event callback.
lv_obj_t *makeOmoteDropdownRow(lv_obj_t *card, const char *name, int y, int height, int dropdownWidth) {
  if (menuStyle == 0) return makeStormyDropdownRow(card, name, y, height, dropdownWidth);
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_pos(row, 0, y);
  lv_obj_set_size(row, 224, height);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  makeLabel(row, name, 14, (height - 16) / 2, &lv_font_montserrat_14, textPrimary());
  lv_obj_t *dropdown = lv_dropdown_create(row);
  lv_obj_set_pos(dropdown, 224 - dropdownWidth - 8, (height - 32) / 2);
  lv_obj_set_size(dropdown, dropdownWidth, 32);
  styleOmoteDropdown(dropdown);
  addPhysicalNavFocusable(dropdown);
  return dropdown;
}
