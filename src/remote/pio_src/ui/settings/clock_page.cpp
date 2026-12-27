#include "ui/settings/clock_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "clock/wall_clock.h"
#include "network/wifi_profiles.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

// 0=Year, 1=Month, 2=Day, 3=Hour(1-12 or 00-23), 4=AM/PM, 5=Minute.
static lv_obj_t *clockRollers[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};

static void buildNumberOptions(char *buffer, size_t size, int start, int end, uint8_t width) {
  buffer[0] = '\0';
  size_t used = 0;
  for (int value = start; value <= end && used + 2 < size; value++) {
    int written = snprintf(buffer + used, size - used, width == 2 ? "%02d\n" : "%d\n", value);
    if (written <= 0 || (size_t)written >= size - used) break;
    used += written;
  }
  if (used > 0 && buffer[used - 1] == '\n') buffer[used - 1] = '\0';
}

static lv_obj_t *makeClockRoller(int index, const char *label, int x, int y, int w,
                                 const char *options, int selected, bool omoteStyle = false) {
  lv_obj_t *lbl = makeLabel(content, label, x, y - 16, &lv_font_montserrat_10,
                            omoteStyle ? textPrimary() : lvRgb(150, 160, 176));
  if (omoteStyle) lv_obj_set_style_text_opa(lbl, LV_OPA_60, 0);
  lv_obj_t *roller = lv_roller_create(content);
  lv_obj_set_pos(roller, x, y);
  lv_obj_set_size(roller, w, 64);
  lv_roller_set_options(roller, options, LV_ROLLER_MODE_NORMAL);
  lv_roller_set_visible_row_count(roller, 3);
  // lv_roller_set_visible_row_count() recomputes and overwrites the height
  // above using whatever font the roller had at that moment (the inherited
  // default, since the 12pt font below is applied after) - forcing it back
  // to 64px here keeps the layout math below (rollerY + fixed gap) reliable
  // regardless of that font-height math, which was leaving too little
  // clearance before the "Set manual time" button.
  lv_obj_set_size(roller, w, 64);
  lv_roller_set_selected(roller, selected, LV_ANIM_OFF);
  if (omoteStyle) {
    styleOmoteRoller(roller);
  } else {
    lv_obj_set_style_bg_color(roller, lvRgb(28, 32, 40), 0);
    lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(roller, lvRgb(58, 72, 92), 0);
    lv_obj_set_style_border_width(roller, 1, 0);
    lv_obj_set_style_radius(roller, 8, 0);
    lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(roller, textPrimary(), 0);
    lv_obj_set_style_bg_color(roller, lvRgb(44, 92, 140), LV_PART_SELECTED);
    lv_obj_set_style_text_color(roller, lv_color_white(), LV_PART_SELECTED);
  }
  // A roller clears LV_OBJ_FLAG_SCROLLABLE and drives its own drag/release
  // logic (lv_roller.c), so the generic elastic-scroll flags used elsewhere
  // in this file don't apply here - the settle-to-selection glide after a
  // drag/flick is entirely governed by this anim_time style property (LVGL's
  // default theme sets 200ms; this project's rollers want a slower, more
  // pronounced "rubber band" pull-back rather than a quick snap).
  lv_obj_set_style_anim_time(roller, 320, 0);
  clockRollers[index] = roller;
  return roller;
}

static void setManualClockEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  tm manual = {};
  manual.tm_year = 2024 + lv_roller_get_selected(clockRollers[0]) - 1900;
  manual.tm_mon = lv_roller_get_selected(clockRollers[1]);
  manual.tm_mday = 1 + lv_roller_get_selected(clockRollers[2]);
  if (clock24Hour) {
    manual.tm_hour = lv_roller_get_selected(clockRollers[3]);
  } else {
    int hour12 = 1 + lv_roller_get_selected(clockRollers[3]);
    bool isPM = lv_roller_get_selected(clockRollers[4]) == 1;
    manual.tm_hour = (hour12 % 12) + (isPM ? 12 : 0);
  }
  manual.tm_min = lv_roller_get_selected(clockRollers[5]);
  manual.tm_sec = 0;
  manual.tm_isdst = -1;
  setenv("TZ", OPENREMOTE_TZ, 1);
  tzset();
  time_t epoch = mktime(&manual);
  if (epoch > 0) {
    manualClockEpoch = (uint64_t)epoch;
    clockUseInternetTime = false;
    saveSettings();
    applyClockMode(true);
    pendingUiRefresh = true;
  }
}

static void chooseClockCity(lv_event_t *e) {
  const char *city = (const char *)lv_event_get_user_data(e);
  if (!city || !wifiOn || !hasSelectedWifiProfile()) return;
  clockCityName = city;
  clockUseInternetTime = true;
  saveSettings();
  applyClockMode();
  requestInternetTimeSync();
  openSettingsView(SETTINGS_CLOCK);
}

static void renderClockCityPageOmote() {
  if (!wifiOn || !hasSelectedWifiProfile()) {
    makeLabel(content, "Connect Wi-Fi before selecting\nan Internet time city.", 12, 70,
              &lv_font_montserrat_12, textPrimary());
    return;
  }
  static const char *cities[] = {
    "Canberra", "Sydney", "Melbourne", "Brisbane", "Perth",
    "Adelaide", "Darwin", "Hobart", "UTC"
  };
  makeLabel(content, "Select nearest city", 8, 4, &lv_font_montserrat_12, textPrimary());
  for (uint8_t i = 0; i < sizeof(cities) / sizeof(cities[0]); i++) {
    lv_obj_t *city = makeOmoteButton(content, cities[i], 8, 34 + i * 40, 224, 36);
    lv_obj_add_event_cb(city, chooseClockCity, LV_EVENT_CLICKED, (void *)cities[i]);
  }
}

void renderClockCityPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderTopBar("Search City", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderClockCityPageOmote();
}

static void renderClockPageOmote() {
  // y=44, not 4 - clears the back button's (8,6)-(50,36) footprint.
  lv_obj_t *toggleCard = makeOmoteCard(content, 44, 3 * 48 + 2);
  makeOmoteRow(toggleCard, "Status bar", clockEnabled ? "Show time in top right" : "Battery only",
               0, 48, &clockEnabled);
  makeOmoteDivider(toggleCard, 48);
  makeOmoteRow(toggleCard, "24-hour clock", clock24Hour ? "Example: 23:45" : "Example: 11:45 PM",
               49, 48, &clock24Hour);
  makeOmoteDivider(toggleCard, 97);
  makeOmoteRow(toggleCard, "Internet time", hasAnyWifiProfile()
    ? "Boot and daily 3am sync" : "Needs a saved Wi-Fi network", 98, 48, &clockUseInternetTime);

  int y = 44 + 3 * 48 + 2 + 12;
  if (clockUseInternetTime) {
    lv_obj_t *cityCard = makeOmoteCard(content, y, 48);
    makeOmoteRow(cityCard, "City", clockCityName.c_str(), 0, 48, nullptr,
      [](lv_event_t *e) { openSettingsView(SETTINGS_CLOCK_CITY); });
    y += 48 + 12;
    lv_obj_t *note = makeLabel(content, "Wi-Fi turns on only while time syncs.", 12, y,
              &lv_font_montserrat_12, textPrimary());
    lv_obj_set_style_text_opa(note, LV_OPA_60, 0);
    return;
  }

  makeLabel(content, "Set manually", 8, y, &lv_font_montserrat_12, textPrimary());
  y += 26;
  // Sized with real headroom, not exactly to the byte: buildNumberOptions()
  // silently drops the LAST entry whenever a buffer has zero slack left,
  // since its own overflow check can't tell "fits exactly" from "doesn't
  // fit" - that's what was dropping December (12), hour 23, and minute 59
  // before (each of those buffers was sized to the exact byte).
  static char yearOptions[420];
  static char monthOptions[48];
  static char dayOptions[110];
  static char hourOptions[48];
  static char minuteOptions[200];
  buildNumberOptions(yearOptions, sizeof(yearOptions), 2024, 2099, 4);
  buildNumberOptions(monthOptions, sizeof(monthOptions), 1, 12, 2);
  buildNumberOptions(dayOptions, sizeof(dayOptions), 1, 31, 2);
  buildNumberOptions(hourOptions, sizeof(hourOptions), clock24Hour ? 0 : 1,
                     clock24Hour ? 23 : 12, 2);
  buildNumberOptions(minuteOptions, sizeof(minuteOptions), 0, 59, 2);

  time_t now = time(nullptr);
  if (now < 1700000000 && manualClockEpoch > 0) now = (time_t)manualClockEpoch;
  tm timeInfo = {};
  if (now >= 1700000000) localtime_r(&now, &timeInfo);
  else {
    timeInfo.tm_year = 2026 - 1900;
    timeInfo.tm_mon = 6;
    timeInfo.tm_mday = 18;
    timeInfo.tm_hour = 12;
    timeInfo.tm_min = 0;
  }
  int hour12 = timeInfo.tm_hour % 12;
  if (hour12 == 0) hour12 = 12;
  bool isPM = timeInfo.tm_hour >= 12;

  int rollerY = y + 16;
  makeClockRoller(0, "Year", 8, rollerY, 44, yearOptions,
                  constrain(timeInfo.tm_year + 1900 - 2024, 0, 75), true);
  makeClockRoller(1, "Mon", 58, rollerY, 30, monthOptions, constrain(timeInfo.tm_mon, 0, 11), true);
  makeClockRoller(2, "Day", 94, rollerY, 30, dayOptions, constrain(timeInfo.tm_mday - 1, 0, 30), true);
  if (clock24Hour) {
    makeClockRoller(3, "Hr", 142, rollerY, 34, hourOptions,
                    constrain(timeInfo.tm_hour, 0, 23), true);
    clockRollers[4] = nullptr;
    makeClockRoller(5, "Min", 190, rollerY, 34, minuteOptions,
                    constrain(timeInfo.tm_min, 0, 59), true);
  } else {
    makeClockRoller(3, "Hr", 130, rollerY, 26, hourOptions,
                    constrain(hour12 - 1, 0, 11), true);
    makeClockRoller(4, "AM/PM", 162, rollerY, 34, "AM\nPM", isPM ? 1 : 0, true);
    makeClockRoller(5, "Min", 202, rollerY, 30, minuteOptions,
                    constrain(timeInfo.tm_min, 0, 59), true);
  }

  lv_obj_t *set = makeOmoteButton(content, "Set manual time", 8, rollerY + 80, 224, 36, lvRgb(0x21, 0x96, 0xF3));
  lv_obj_add_event_cb(set, setManualClockEvent, LV_EVENT_CLICKED, nullptr);
}

void renderClockPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  renderTopBar("Clock", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderClockPageOmote();
}
