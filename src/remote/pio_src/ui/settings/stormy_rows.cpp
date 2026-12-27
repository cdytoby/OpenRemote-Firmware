#include "ui/settings/stormy_rows.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "ui/physical_nav.h"
#include "ui/settings/setting_row.h"

// ---------------------------------------------------------------------------
// Stormy settings style (menuStyle 2). Settings pages only - the Activities
// and device pages are untouched in every style. Deep storm-blue gradient
// behind the page, solid navy cards with a hairline blue border, one electric
// blue for everything active, no row icons (the rows are too narrow for an
// icon and a title). Pages without a Stormy renderer of their own fall back
// to the OpenRemote renderers, which is what any menuStyle other than 1 does.
// Cards are solid rather than translucent: they scroll over the gradient, and
// every scroll frame would otherwise alpha-blend the whole list.
// ---------------------------------------------------------------------------
void styleStormySwitch(lv_obj_t *sw) {
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, lvRgb(38, 50, 76), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(38, 50, 76), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lvRgb(58, 139, 255), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_grad_color(sw, lvRgb(31, 99, 232), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_grad_dir(sw, LV_GRAD_DIR_VER, LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sw, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_KNOB);
  // Negative pad keeps the knob inside the track, like the reference toggles.
  lv_obj_set_style_pad_all(sw, -3, LV_PART_KNOB);
}

void styleStormySlider(lv_obj_t *sl) {
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sl, lvRgb(30, 42, 68), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lvRgb(31, 99, 232), LV_PART_INDICATOR);
  lv_obj_set_style_bg_grad_color(sl, lvRgb(90, 162, 255), LV_PART_INDICATOR);
  lv_obj_set_style_bg_grad_dir(sl, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_INDICATOR);
  // One large plain white knob: 26px across on the 8px track (9px knob pad
  // each side). The first version ringed a 20px knob in blue, which was both
  // disliked and hard to catch with a finger.
  lv_obj_set_style_radius(sl, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_bg_color(sl, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_border_width(sl, 0, LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, 9, LV_PART_KNOB);
  // And a generous touch target around the whole slider, so a press a little
  // above, below or beside the track still takes hold of it.
  lv_obj_set_ext_click_area(sl, 12);
}

void styleStormyDropdown(lv_obj_t *dropdown) {
  lv_obj_set_style_text_font(dropdown, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(dropdown, textPrimary(), 0);
  lv_obj_set_style_bg_color(dropdown, lvRgb(20, 34, 62), 0);
  lv_obj_set_style_bg_opa(dropdown, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(dropdown, 1, 0);
  lv_obj_set_style_border_color(dropdown, lvRgb(52, 88, 150), 0);
  lv_obj_set_style_border_opa(dropdown, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(dropdown, 15, 0);   // a pill at 30px tall
  lv_obj_set_style_pad_left(dropdown, 12, 0);
  lv_obj_set_style_pad_right(dropdown, 10, 0);
  lv_obj_set_style_text_color(dropdown, lvRgb(90, 162, 255), LV_PART_INDICATOR);
  lv_obj_add_flag(dropdown, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_dropdown_set_selected_highlight(dropdown, true);
  lv_obj_t *list = lv_dropdown_get_list(dropdown);
  lv_obj_set_style_bg_color(list, lvRgb(13, 22, 42), 0);
  lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(list, 1, 0);
  lv_obj_set_style_border_color(list, lvRgb(52, 88, 150), 0);
  lv_obj_set_style_radius(list, 12, 0);
  lv_obj_set_style_text_font(list, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(list, lvRgb(190, 202, 222), 0);
  lv_obj_set_style_bg_color(list, lvRgb(43, 123, 255), LV_PART_SELECTED);
  lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_SELECTED);
  lv_obj_set_style_text_color(list, lv_color_white(), LV_PART_SELECTED);
}

// The storm gradient behind a Stormy settings page. configureContent() clears
// the gradient again, so no other page inherits it.
void applyStormyBackground() {
  lv_obj_set_style_bg_color(content, lvRgb(9, 18, 36), 0);
  lv_obj_set_style_bg_grad_color(content, lvRgb(18, 54, 127), 0);
  lv_obj_set_style_bg_grad_dir(content, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(content, LV_OPA_COVER, 0);
}

lv_obj_t *makeStormyCard(lv_obj_t *parent, int y, int height) {
  lv_obj_t *card = lv_obj_create(parent);
  lv_obj_remove_style_all(card);
  lv_obj_set_pos(card, 8, y);
  lv_obj_set_size(card, 224, height);
  lv_obj_set_style_bg_color(card, lvRgb(13, 22, 42), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, lvRgb(34, 54, 92), 0);
  lv_obj_set_style_border_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, 14, 0);
  lv_obj_set_style_clip_corner(card, false, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(card, LV_OBJ_FLAG_GESTURE_BUBBLE);
  return card;
}

void makeStormyDivider(lv_obj_t *card, int y) {
  lv_obj_t *line = lv_obj_create(card);
  lv_obj_remove_style_all(line);
  lv_obj_set_pos(line, 14, y);
  lv_obj_set_size(line, 194, 1);
  lv_obj_set_style_bg_color(line, lvRgb(27, 40, 66), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
  lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(line, LV_OBJ_FLAG_CLICKABLE);
}

void makeStormySection(lv_obj_t *parent, const char *text, int y) {
  makeLabel(parent, text, 12, y, &lv_font_montserrat_14, textPrimary());
}

// One row in a Stormy card: title, an optional muted subtitle under it, and on
// the right either a switch, or a muted value plus a blue chevron when the row
// opens a page.
lv_obj_t *makeStormyRowEx(lv_obj_t *card, const char *name, const char *sub,
                          const char *value, int y, int height, bool *switchTarget,
                          lv_event_cb_t clickCallback, lv_obj_t **nameLabelOut,
                          lv_obj_t **subLabelOut) {
  const lv_color_t muted = lvRgb(142, 155, 180);
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_pos(row, 1, y);
  lv_obj_set_size(row, 222, height);
  lv_obj_set_style_radius(row, 13, 0);
  lv_obj_set_style_bg_color(row, lvRgb(22, 36, 66), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
  if (clickCallback) {
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, clickCallback, LV_EVENT_CLICKED, nullptr);
  } else {
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
  }
  bool hasSub = sub && sub[0];
  lv_obj_t *nameLabel = makeLabel(row, name, 14, hasSub ? height / 2 - 17 : (height - 17) / 2,
                                  &lv_font_montserrat_14, textPrimary());
  if (nameLabelOut) *nameLabelOut = nameLabel;
  if (hasSub) {
    lv_obj_t *subLabel = makeLabel(row, sub, 14, height / 2 + 3, &lv_font_montserrat_10, muted);
    if (subLabelOut) *subLabelOut = subLabel;
    // One line, cut short with an ellipsis. LONG_DOT only truncates a label
    // whose height is fixed; left to size itself it wrapped onto a second line
    // and ran through the divider below ("+0.00% in last 24 hours"). Rows with
    // neither a switch nor a right-hand value get the full width.
    bool hasValue = value && value[0];
    lv_obj_set_width(subLabel, switchTarget ? 140 : (hasValue ? 100 : 190));
    lv_obj_set_height(subLabel, 13);
    lv_label_set_long_mode(subLabel, LV_LABEL_LONG_DOT);
  }
  if (switchTarget) {
    lv_obj_t *sw = lv_switch_create(row);
    lv_obj_set_size(sw, 40, 22);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -12, 0);
    styleStormySwitch(sw);
    if (*switchTarget) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, switchEvent, LV_EVENT_VALUE_CHANGED, switchTarget);
    addPhysicalNavFocusable(sw);
  } else if (clickCallback) {
    if (value && value[0]) {
      lv_obj_t *valueLabel = makeLabel(row, value, 86, (height - 13) / 2,
                                       &lv_font_montserrat_10, muted);
      lv_obj_set_width(valueLabel, 104);
      lv_obj_set_style_text_align(valueLabel, LV_TEXT_ALIGN_RIGHT, 0);
      lv_label_set_long_mode(valueLabel, LV_LABEL_LONG_DOT);
    }
    makeLabel(row, LV_SYMBOL_RIGHT, 198, (height - 15) / 2, &lv_font_montserrat_12,
              lvRgb(90, 162, 255));
    addPhysicalNavFocusable(row);
  }
  return row;
}

lv_obj_t *makeStormyRow(lv_obj_t *card, const char *name, const char *sub,
                        const char *value, int y, int height, bool *switchTarget,
                        lv_event_cb_t clickCallback) {
  return makeStormyRowEx(card, name, sub, value, y, height, switchTarget, clickCallback,
                         nullptr, nullptr);
}

// A Stormy row with a pill dropdown docked on the right. Returns the dropdown
// unconfigured, so the caller sets its options, selection and event.
lv_obj_t *makeStormyDropdownRow(lv_obj_t *card, const char *name, int y, int height,
                                int dropdownWidth) {
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_pos(row, 1, y);
  lv_obj_set_size(row, 222, height);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
  makeLabel(row, name, 14, (height - 17) / 2, &lv_font_montserrat_14, textPrimary());
  lv_obj_t *dropdown = lv_dropdown_create(row);
  lv_obj_set_pos(dropdown, 222 - dropdownWidth - 10, (height - 30) / 2);
  lv_obj_set_size(dropdown, dropdownWidth, 30);
  styleStormyDropdown(dropdown);
  addPhysicalNavFocusable(dropdown);
  return dropdown;
}
