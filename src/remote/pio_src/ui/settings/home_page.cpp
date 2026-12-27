#include "ui/settings/home_page.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "display/lcd_panel.h"
#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/battery_card.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/stormy_rows.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static void renderSettingsHomeStormy() {
  // The page dots float over the list on a small pill here (drawDots()), so
  // the list runs to the bottom edge instead of stopping short of them.
  lv_obj_set_height(content, LCD_H - 42);
  applyStormyBackground();
  const int rowH = 44;
  const lv_color_t muted = lvRgb(142, 155, 180);

  // Battery summary at the top, opening the Battery page.
  float percent = readBatteryPercent();
  int level = percent < 0.0f ? 0 : (int)roundf(percent);
  lv_obj_t *hero = makeStormyCard(content, 8, 58);
  lv_obj_set_style_bg_color(hero, lvRgb(20, 38, 80), 0);
  lv_obj_set_style_bg_grad_color(hero, lvRgb(13, 22, 42), 0);
  lv_obj_set_style_bg_grad_dir(hero, LV_GRAD_DIR_HOR, 0);
  lv_obj_set_style_bg_color(hero, lvRgb(26, 48, 96), LV_STATE_PRESSED);
  lv_obj_add_flag(hero, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(hero, [](lv_event_t *e) { openSettingsView(SETTINGS_BATTERY); },
                      LV_EVENT_CLICKED, nullptr);
  addPhysicalNavFocusable(hero);
  makeLabel(hero, "Remote battery", 12, 8, &lv_font_montserrat_10, muted);
  char percentText[8];
  if (percent < 0.0f) strlcpy(percentText, "--%", sizeof(percentText));
  else snprintf(percentText, sizeof(percentText), "%d%%", level);
  lv_obj_t *percentLabel = makeLabel(hero, percentText, 12, 22, &lv_font_montserrat_24, textPrimary());

  lv_color_t chipColour = chargingState ? lvRgb(61, 214, 140) : lvRgb(90, 162, 255);
  lv_obj_t *chip = lv_obj_create(hero);
  lv_obj_remove_style_all(chip);
  lv_obj_set_size(chip, 78, 16);
  lv_obj_set_pos(chip, 222 - 10 - 78, 8);
  lv_obj_set_style_radius(chip, 8, 0);
  lv_obj_set_style_bg_color(chip, chipColour, 0);
  lv_obj_set_style_bg_opa(chip, (lv_opa_t)40, 0);
  lv_obj_set_style_border_width(chip, 1, 0);
  lv_obj_set_style_border_color(chip, chipColour, 0);
  lv_obj_set_style_border_opa(chip, LV_OPA_70, 0);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *chipLabel = makeLabel(chip, chargingState ? "CHARGING" : "ON BATTERY", 0, 1,
                                  &lv_font_montserrat_10, chipColour);
  lv_obj_set_width(chipLabel, 78);
  lv_obj_set_style_text_align(chipLabel, LV_TEXT_ALIGN_CENTER, 0);

  lv_color_t barColour = level < 10 ? lvRgb(255, 77, 94)
                       : level < 20 ? lvRgb(245, 165, 36)
                                    : lvRgb(61, 214, 140);
  lv_obj_t *track = lv_obj_create(hero);
  lv_obj_remove_style_all(track);
  lv_obj_set_pos(track, 96, 36);
  lv_obj_set_size(track, 114, 6);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, lvRgb(30, 42, 68), 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *fill = lv_obj_create(hero);
  lv_obj_remove_style_all(fill);
  lv_obj_set_pos(fill, 96, 36);
  lv_obj_set_size(fill, max(6, 114 * level / 100), 6);
  lv_obj_set_style_radius(fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(fill, barColour, 0);
  lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(fill, LV_OBJ_FLAG_CLICKABLE);
  registerSettingsBatteryCard(hero, percentLabel, fill, chip, chipLabel, true, percent);

  int y = 78;
  makeStormySection(content, "Connections", y);
  y += 20;
  lv_obj_t *connections = makeStormyCard(content, y, 3 * rowH + 2);
  int ry = 0;
  String wifiState = !wifiOn ? "Off" : (WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "Tap to scan networks");
  makeStormyRow(connections, "Wi-Fi", wifiState.c_str(), nullptr, ry, rowH, &wifiOn,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e) && wifiOn) openSettingsView(SETTINGS_WIFI);
    });
  makeStormyDivider(connections, ry + rowH); ry += rowH + 1;
  const char *bluetoothState = bleConnected ? "Connected" :
    (blePairingMode ? "Pairing" : (bleBonded ? "Paired" : (bluetoothOn ? "Not paired" : "Off")));
  makeStormyRow(connections, "Bluetooth", bluetoothState, nullptr, ry, rowH, &bluetoothOn,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e)) openSettingsView(SETTINGS_BLUETOOTH);
    });
  makeStormyDivider(connections, ry + rowH); ry += rowH + 1;
  makeStormyRow(connections, "Wi-Fi Config", nullptr, "QR code", ry, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_WIFI_QR); });
  y += 3 * rowH + 2 + 12;

  makeStormySection(content, "Preferences", y);
  y += 20;
  lv_obj_t *preferencesCard = makeStormyCard(content, y, 3 * rowH + 2);
  char brightnessText[8];
  snprintf(brightnessText, sizeof(brightnessText), "%u%%", (unsigned)brightness);
  makeStormyRow(preferencesCard, "Display", nullptr, brightnessText, 0, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_DISPLAY); });
  makeStormyDivider(preferencesCard, rowH);
  makeStormyRow(preferencesCard, "Clock", clockUseInternetTime ? "Internet time" : "Manual time",
    nullptr, rowH + 1, rowH, &clockEnabled,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e)) openSettingsView(SETTINGS_CLOCK);
    });
  makeStormyDivider(preferencesCard, 2 * rowH + 1);
  makeStormyRow(preferencesCard, "Buttons", nullptr,
    "IR / Chromecast", 2 * rowH + 2, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_BUTTONS); });
  y += 3 * rowH + 2 + 12;

  makeStormySection(content, "System", y);
  y += 20;
  // Debug stays hidden unless About > Debug Menu is on, and the card is sized
  // to match - a fixed height with a missing row would leave a hole.
  int systemRows = debugMenuVisible ? 3 : 2;
  lv_obj_t *systemCard = makeStormyCard(content, y, systemRows * rowH + systemRows - 1);
  ry = 0;
  if (debugMenuVisible) {
    makeStormyRow(systemCard, "Debug", nullptr, nullptr, ry, rowH, nullptr,
      [](lv_event_t *e) { openSettingsView(SETTINGS_DEBUG); });
    makeStormyDivider(systemCard, ry + rowH); ry += rowH + 1;
  }
  makeStormyRow(systemCard, "Backup / Restore", nullptr, nullptr, ry, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_BACKUP); });
  makeStormyDivider(systemCard, ry + rowH); ry += rowH + 1;
  makeStormyRow(systemCard, "About", nullptr, "v" OPENREMOTE_VERSION_STRING, ry, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_ABOUT); });
}

static void renderSettingsHomeOmote() {
  const int rowH = 48;
  // Wi-Fi, Bluetooth, Clock, Wi-Fi Config, Display, Buttons, Debug,
  // Backup / Restore, About. Keep this in step with the makeOmoteRow() calls
  // below - the card is a fixed height, so it cannot notice on its own.
  const int rowCount = 9;
  // Battery summary first, above Wi-Fi, as in the OpenRemote style.
  makeOmoteBatteryCard(8);
  lv_obj_t *card = makeOmoteCard(content, 74, rowCount * rowH + (rowCount - 1));
  int y = 0;
  String wifiState = !wifiOn ? "Off" : (WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "Tap to scan networks");
  makeOmoteRow(card, "Wi-Fi", wifiState.c_str(), y, rowH, &wifiOn,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e) && wifiOn) openSettingsView(SETTINGS_WIFI);
    });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  const char *bluetoothState = bleConnected ? "Connected" :
    (blePairingMode ? "Pairing" : (bleBonded ? "Paired" : (bluetoothOn ? "Not paired" : "Off")));
  makeOmoteRow(card, "Bluetooth", bluetoothState, y, rowH, &bluetoothOn,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e)) openSettingsView(SETTINGS_BLUETOOTH);
    });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  makeOmoteRow(card, "Clock", clockUseInternetTime ? "Internet time and manual wheels" : "Manual time wheels", y, rowH, &clockEnabled,
    [](lv_event_t *e) {
      if (lv_event_get_target(e) == lv_event_get_current_target(e)) openSettingsView(SETTINGS_CLOCK);
    });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  makeOmoteRow(card, "Wi-Fi Config", WiFi.status() == WL_CONNECTED ? "Scan QR to open WebConfig" : "Scan QR to join setup network", y, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_WIFI_QR); });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  makeOmoteRow(card, "Display", "Brightness, sleep, wake", y, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_DISPLAY); });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  makeOmoteRow(card, "Buttons", "Backlight and hold behaviour", y, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_BUTTONS); });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  // Hidden unless Settings > About > Debug Menu is on.
  if (debugMenuVisible) {
    makeOmoteRow(card, "Debug", "Touch, display, sensors and microphone", y, rowH, nullptr,
      [](lv_event_t *e) { openSettingsView(SETTINGS_DEBUG); });
    makeOmoteDivider(card, y + rowH); y += rowH + 1;
  }
  makeOmoteRow(card, "Backup / Restore", "Full configuration backups", y, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_BACKUP); });
  makeOmoteDivider(card, y + rowH); y += rowH + 1;
  makeOmoteRow(card, "About", "Version, device and battery information", y, rowH, nullptr,
    [](lv_event_t *e) { openSettingsView(SETTINGS_ABOUT); });
}

void renderSettingsHome() {
  setCinematicBackground(false);
  // Full height in both menu styles: the page dots float over the list on
  // their pill (drawDots()) instead of the list stopping short of them.
  configureContent(42, LCD_H - 42, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(content, 20, 0);
  renderTopBar("Settings", false);
  if (menuStyle == 0) {
    renderSettingsHomeStormy();
    return;
  }
  // OMOTE layouts, drawn Stormy in style 2
  renderSettingsHomeOmote();
}

void bluetoothPairEvent(lv_event_t *e) {
  startBluetoothPairing();
  pendingUiRefresh = true;
}
