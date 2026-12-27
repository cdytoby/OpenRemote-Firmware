#include "ui/omote_controls.h"

#include <Arduino.h>
#include <lvgl.h>

#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/settings/stormy_rows.h"

// Flat-palette versions of stylePanel/makeButton/dropdown/roller/keyboard-key
// for pages rendered under Menu Style "Omote" - no OpenRemote_2.0 equivalent
// exists for buttons, dropdowns, rollers or a text-entry keyboard, so these
// simply carry the same 0x303030/0x505050/0x2196F3 palette and 8px radius
// used everywhere else in that style, rather than the OpenRemote-style
// controls' own darker/bordered look.
static void styleOmotePanel(lv_obj_t *obj, lv_color_t bg) {
  if (menuStyle == 0) {
    // OMOTE's accent blue becomes the Stormy blue gradient, its greys become a
    // navy panel with the blue hairline, and any other colour (a warning red,
    // say) keeps its meaning and only takes the Stormy shape.
    bool accent = bg.full == lvRgb(0x21, 0x96, 0xF3).full;
    bool grey = bg.full == lvRgb(0x50, 0x50, 0x50).full ||
                bg.full == lvRgb(0x30, 0x30, 0x30).full ||
                bg.full == lvRgb(0x42, 0x42, 0x42).full;
    lv_color_t top = accent ? lvRgb(58, 139, 255) : (grey ? lvRgb(20, 34, 62) : bg);
    lv_obj_set_style_bg_color(obj, top, 0);
    lv_obj_set_style_bg_grad_color(obj, accent ? lvRgb(31, 99, 232) : top, 0);
    lv_obj_set_style_bg_grad_dir(obj, accent ? LV_GRAD_DIR_VER : LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, grey ? 1 : 0, 0);
    lv_obj_set_style_border_color(obj, lvRgb(52, 88, 150), 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 14, 0);
    lv_obj_set_style_pad_all(obj, 8, 0);
    return;
  }
  lv_obj_set_style_bg_color(obj, bg, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_radius(obj, 8, 0);
  lv_obj_set_style_pad_all(obj, 8, 0);
}

lv_obj_t *makeOmoteButton(lv_obj_t *parent, const char *text, int x, int y, int w, int h,
                          lv_color_t bg) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_pos(btn, x, y);
  lv_obj_set_size(btn, w, h);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_color_filter_opa(btn, LV_OPA_TRANSP, LV_STATE_PRESSED);
  styleOmotePanel(btn, bg);
  lv_obj_t *label = lv_label_create(btn);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(label, textPrimary(), 0);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_center(label);
  return btn;
}

// Recreates the OpenRemote brand mark (WebConfig's .logo: a filled centre
// dot + a ring, both brand blue, with a soft outer glow) using plain LVGL
// circles rather than a bitmap asset - there's no image file for it bundled
// into this firmware, but the CSS recipe gives an exact, reproducible
// layout: glow ~100% of diameter, ring ~62%, dot ~30%, all centred.
lv_obj_t *makeOpenRemoteLogoEmblem(lv_obj_t *parent, int centerX, int centerY, int diameter) {
  lv_color_t brandBlue = lvRgb(0x2F, 0x8C, 0xFF);

  lv_obj_t *glow = lv_obj_create(parent);
  lv_obj_remove_style_all(glow);
  lv_obj_set_size(glow, diameter, diameter);
  lv_obj_align(glow, LV_ALIGN_TOP_LEFT, centerX - diameter / 2, centerY - diameter / 2);
  lv_obj_set_style_radius(glow, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(glow, brandBlue, 0);
  lv_obj_set_style_bg_opa(glow, LV_OPA_20, 0);
  lv_obj_clear_flag(glow, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(glow, LV_OBJ_FLAG_CLICKABLE);

  int ringSize = (int)(diameter * 0.62f);
  lv_obj_t *ring = lv_obj_create(parent);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, ringSize, ringSize);
  lv_obj_align(ring, LV_ALIGN_TOP_LEFT, centerX - ringSize / 2, centerY - ringSize / 2);
  lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(ring, brandBlue, 0);
  lv_obj_set_style_border_width(ring, max(3, diameter / 12), 0);
  lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);

  int dotSize = (int)(diameter * 0.30f);
  lv_obj_t *dot = lv_obj_create(parent);
  lv_obj_remove_style_all(dot);
  lv_obj_set_size(dot, dotSize, dotSize);
  lv_obj_align(dot, LV_ALIGN_TOP_LEFT, centerX - dotSize / 2, centerY - dotSize / 2);
  lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(dot, brandBlue, 0);
  lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);

  return dot;
}

// Matches gui_settings.cpp's dropdown styling exactly: box and open-list both
// on color_primary (0x303030), 1px 0x505050 border on the list only.
void styleOmoteDropdown(lv_obj_t *dropdown) {
  if (menuStyle == 0) { styleStormyDropdown(dropdown); return; }
  lv_obj_set_style_text_font(dropdown, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(dropdown, textPrimary(), 0);
  lv_obj_set_style_bg_color(dropdown, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_bg_opa(dropdown, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(dropdown, 0, 0);
  lv_obj_set_style_radius(dropdown, 8, 0);
  lv_obj_set_style_pad_left(dropdown, 8, 0);
  lv_obj_add_flag(dropdown, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_dropdown_set_selected_highlight(dropdown, true);
  lv_obj_t *list = lv_dropdown_get_list(dropdown);
  lv_obj_set_style_bg_color(list, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_border_width(list, 1, 0);
  lv_obj_set_style_border_color(list, lvRgb(0x50, 0x50, 0x50), 0);
  // The list never inherited a text colour of its own before, so unselected
  // options fell back to the default theme's dark text - unreadable on this
  // dark background. Matches the muted sub-label look used elsewhere
  // (textPrimary() at LV_OPA_60) rather than a plain near-white, which read
  // as too bright/harsh for a whole list of options.
  lv_obj_set_style_text_color(list, lvRgb(0xAC, 0xAC, 0xAC), 0);
  lv_obj_set_style_bg_color(list, lvRgb(0x21, 0x96, 0xF3), LV_PART_SELECTED);
  lv_obj_set_style_text_color(list, lv_color_white(), LV_PART_SELECTED);

}

void styleOmoteRoller(lv_obj_t *roller) {
  if (menuStyle == 0) {
    lv_obj_set_style_bg_color(roller, lvRgb(20, 34, 62), 0);
    lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(roller, 1, 0);
    lv_obj_set_style_border_color(roller, lvRgb(52, 88, 150), 0);
    lv_obj_set_style_border_opa(roller, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(roller, 14, 0);
    lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(roller, lvRgb(190, 202, 222), 0);
    lv_obj_set_style_bg_color(roller, lvRgb(43, 123, 255), LV_PART_SELECTED);
    lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, LV_PART_SELECTED);
    lv_obj_set_style_text_color(roller, lv_color_white(), LV_PART_SELECTED);
    return;
  }
  lv_obj_set_style_bg_color(roller, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(roller, 0, 0);
  lv_obj_set_style_radius(roller, 8, 0);
  lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(roller, textPrimary(), 0);
  lv_obj_set_style_bg_color(roller, lvRgb(0x21, 0x96, 0xF3), LV_PART_SELECTED);
  lv_obj_set_style_text_color(roller, lv_color_white(), LV_PART_SELECTED);
}

lv_obj_t *makeOmoteKeyboardKey(lv_obj_t *parent, lv_event_cb_t clickCallback,
                               const char *label, const char *key, int x, int y, int w, int h,
                               lv_color_t bg) {
  lv_obj_t *button = lv_btn_create(parent);
  lv_obj_set_pos(button, x, y);
  lv_obj_set_size(button, w, h);
  lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_radius(button, 6, 0);
  lv_obj_set_style_bg_color(button, bg, 0);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(button, 0, 0);
  lv_obj_set_style_shadow_width(button, 0, 0);
  lv_obj_set_style_pad_all(button, 0, 0);
  lv_obj_set_style_bg_color(button, lvRgb(0x21, 0x96, 0xF3), LV_STATE_PRESSED);
  if (menuStyle == 0) {
    // Navy keys with the Stormy hairline; OMOTE's blue keys and the pressed
    // state become the Stormy blue.
    bool accent = bg.full == lvRgb(0x21, 0x96, 0xF3).full;
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(button, accent ? lvRgb(43, 123, 255) : lvRgb(20, 34, 62), 0);
    lv_obj_set_style_border_width(button, accent ? 0 : 1, 0);
    lv_obj_set_style_border_color(button, lvRgb(52, 88, 150), 0);
    lv_obj_set_style_border_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lvRgb(43, 123, 255), LV_STATE_PRESSED);
  }
  lv_obj_add_event_cb(button, clickCallback, LV_EVENT_CLICKED, (void *)key);
  lv_obj_t *text = lv_label_create(button);
  lv_label_set_text(text, label);
  lv_obj_set_style_text_font(text, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(text, textPrimary(), 0);
  lv_obj_clear_flag(text, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(text);
  return button;
}
