#include "ui/settings/about_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "core/version.h"
#include "display/lcd_panel.h"
#include "network/setup_access_point.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/debug_page.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"
#include "web/webconfig_page.h"

static void renderAboutPageOmote() {
  // Everything starts below the back button's (8,6)-(50,36) footprint; the
  // card used to sit at y=34 and cover its lower edge.
  lv_obj_t *nameLabel = makeLabel(content, "OpenRemote", 0, 44, &lv_font_montserrat_16, textPrimary());
  lv_obj_set_width(nameLabel, LCD_W);
  lv_obj_set_style_text_align(nameLabel, LV_TEXT_ALIGN_CENTER, 0);

  const int rowH = 48;
  // Six rows now: the five information rows plus the Debug Menu switch.
  lv_obj_t *infoCard = makeOmoteCard(content, 74, 6 * rowH + 5);
  String webVersion = installedWebConfigVersion();
  makeOmoteRow(infoCard, "Firmware", OPENREMOTE_VERSION_TEXT, 0, rowH, nullptr);
  makeOmoteDivider(infoCard, rowH);
  makeOmoteRow(infoCard, "Hardware", "OMOTE Rev 5 / ESP32-S3", rowH + 1, rowH, nullptr);
  makeOmoteDivider(infoCard, 2 * rowH + 1);
  makeOmoteRow(infoCard, "WebConfig", webVersion.length() ? webVersion.c_str() : "Not installed",
               2 * rowH + 2, rowH, nullptr);
  makeOmoteDivider(infoCard, 3 * rowH + 2);
  makeOmoteRow(infoCard, "Setup network", setupApSsid.c_str(), 3 * rowH + 3, rowH, nullptr);
  makeOmoteDivider(infoCard, 4 * rowH + 3);
  makeOmoteRow(infoCard, "SD Card", sdStatusText, 4 * rowH + 4, rowH, nullptr);
  makeOmoteDivider(infoCard, 5 * rowH + 4);
  // The only way to reveal Settings > Debug. Placed here, at the bottom of the
  // page nobody visits by accident, rather than anywhere it could be flipped on
  // while looking for something else.
  makeOmoteRow(infoCard, "Debug Menu", "Show Debug in Settings",
               5 * rowH + 5, rowH, &debugMenuVisible);
  // No battery section here any more: the battery card at the top of Settings
  // opens Settings > Battery, which has the same figures.

  // The same two restart buttons as the bottom of Settings > Debug, so a
  // restart does not need the hidden Debug menu switched on first.
  int rebootY = 74 + 6 * rowH + 5 + 20;
  lv_obj_t *softButton = makeOmoteButton(content, "Soft reboot", 8, rebootY, 108, 42, lvRgb(0x50, 0x50, 0x50));
  lv_obj_t *hardButton = makeOmoteButton(content, "Hard reboot", 124, rebootY, 108, 42, lvRgb(115, 38, 45));
  lv_obj_add_event_cb(softButton, debugRebootButtonEvent, LV_EVENT_CLICKED, (void *)(uintptr_t)false);
  lv_obj_add_event_cb(hardButton, debugRebootButtonEvent, LV_EVENT_CLICKED, (void *)(uintptr_t)true);
  addPhysicalNavFocusable(softButton);
  addPhysicalNavFocusable(hardButton);
}

void renderAboutPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderTopBar("About", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderAboutPageOmote();
}
