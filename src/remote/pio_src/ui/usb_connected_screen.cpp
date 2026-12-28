#include "ui/usb_connected_screen.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "usb/usb_serial.h"

bool usbConnectedScreenShown = false;

// Shown in place of the Activities page while OpenRemote Studio is talking to
// the remote over USB. Two purposes: it tells the user the link is live, and
// it makes it obvious the remote is busy rather than idle - a transfer can
// take minutes and previously looked like nothing was happening at all.
void renderUsbConnectedScreen() {
  const int centreX = LCD_W / 2;
  const int centreY = 118;
  lv_color_t brandBlue = lvRgb(0x2F, 0x8C, 0xFF);

  // Soft outer glow, then a ring, then the filled disc the symbol sits on -
  // same construction as makeOpenRemoteLogoEmblem() so the two screens feel
  // like one family.
  lv_obj_t *glow = lv_obj_create(content);
  lv_obj_remove_style_all(glow);
  lv_obj_set_size(glow, 132, 132);
  lv_obj_align(glow, LV_ALIGN_TOP_LEFT, centreX - 66, centreY - 66);
  lv_obj_set_style_radius(glow, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(glow, brandBlue, 0);
  lv_obj_set_style_bg_opa(glow, LV_OPA_20, 0);
  lv_obj_clear_flag(glow, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(glow, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t *ring = lv_obj_create(content);
  lv_obj_remove_style_all(ring);
  lv_obj_set_size(ring, 96, 96);
  lv_obj_align(ring, LV_ALIGN_TOP_LEFT, centreX - 48, centreY - 48);
  lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(ring, lvRgb(0x64, 0xD2, 0xFF), 0);
  lv_obj_set_style_border_width(ring, 4, 0);
  lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t *disc = lv_obj_create(content);
  lv_obj_remove_style_all(disc);
  lv_obj_set_size(disc, 74, 74);
  lv_obj_align(disc, LV_ALIGN_TOP_LEFT, centreX - 37, centreY - 37);
  lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(disc, brandBlue, 0);
  lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, 0);
  lv_obj_clear_flag(disc, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(disc, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t *icon = makeLabel(content, LV_SYMBOL_USB, 0, centreY - 16,
                             &lv_font_montserrat_24, lv_color_white());
  lv_obj_set_width(icon, LCD_W);
  lv_obj_set_style_text_align(icon, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *heading = makeLabel(content, "USB Connected", 0, 194,
                                &lv_font_montserrat_20, textPrimary());
  lv_obj_set_width(heading, LCD_W);
  lv_obj_set_style_text_align(heading, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *subtitle = makeLabel(content, "Use OpenRemote Studio on your computer", 0, 224,
                                 &lv_font_montserrat_12, textPrimary());
  lv_obj_set_width(subtitle, LCD_W);
  lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(subtitle, LV_OPA_60, 0);

  // Only the transfer warning earns a third line. The idle text that used to
  // sit here ("Manage this remote from Studio while connected") said nothing
  // the subtitle above does not already say, and at 240px the subtitle wraps
  // to two lines, so its second line ran straight through this one at the
  // fixed y of 246 - two labels drawn over each other on every USB connect
  // that was not a fresh install.
  if (usbSdTransferActive()) {
    lv_obj_t *hint = makeLabel(content, "Transferring files - keep the cable attached",
                               0, 246, &lv_font_montserrat_10, textPrimary());
    lv_obj_set_width(hint, LCD_W);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_opa(hint, LV_OPA_40, 0);
    // Sit below however many lines the subtitle actually took rather than at
    // a hard-coded y, so this cannot collide again if the wording changes.
    lv_obj_update_layout(subtitle);
    lv_obj_align_to(hint, subtitle, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);
  }
}
