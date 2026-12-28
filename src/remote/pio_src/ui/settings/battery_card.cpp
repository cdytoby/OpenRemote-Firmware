#include "ui/settings/battery_card.h"

#include <Arduino.h>
#include <lvgl.h>

#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "power/display_sleep.h"
#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "ui/physical_nav.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"

/*
  The battery summary atop Settings. Since 5.91 the Settings page is built
  once and kept for instant swipes, so a figure drawn at build time stayed
  frozen until the menu was rebuilt by opening and closing a sub-page.
  Remembered here and refreshed in place by serviceSettingsBatteryCard().
*/
struct SettingsBatteryCardUi {
  lv_obj_t *card = nullptr;
  lv_obj_t *percent = nullptr;
  lv_obj_t *fill = nullptr;
  lv_obj_t *chip = nullptr;
  lv_obj_t *chipLabel = nullptr;
  bool stormy = false;
  int level = -1;
  bool charging = false;
};

static SettingsBatteryCardUi settingsBatteryCardUi;

static void settingsBatteryCardDeleted(lv_event_t *e) {
  // A rebuild creates the new card before the old one is deleted; only forget
  // the card that is actually going.
  if (settingsBatteryCardUi.card == lv_event_get_target(e)) {
    settingsBatteryCardUi = SettingsBatteryCardUi();
  }
}

void registerSettingsBatteryCard(lv_obj_t *card, lv_obj_t *percent, lv_obj_t *fill,
                                 lv_obj_t *chip, lv_obj_t *chipLabel, bool stormy,
                                 float percentValue) {
  SettingsBatteryCardUi &ui = settingsBatteryCardUi;
  ui.card = card;
  ui.percent = percent;
  ui.fill = fill;
  ui.chip = chip;
  ui.chipLabel = chipLabel;
  ui.stormy = stormy;
  ui.level = percentValue < 0.0f ? -1 : (int)roundf(percentValue);
  ui.charging = chargingState;
  lv_obj_add_event_cb(card, settingsBatteryCardDeleted, LV_EVENT_DELETE, nullptr);
}

// force: the page has just come into view (swiped to, or the screen woke on
// it), so read the gauge now rather than at the next 2 s check. Whatever it
// changes marks the page's snapshot stale, and the next one is retaken.
void serviceSettingsBatteryCard(unsigned long now, bool force) {
  static unsigned long nextCheckMs = 0;
  SettingsBatteryCardUi &ui = settingsBatteryCardUi;
  if (!ui.card || displaySleeping || (!force && (int32_t)(now - nextCheckMs) < 0)) return;
  nextCheckMs = now + 2000UL;
  float percent = readBatteryPercent();
  int level = percent < 0.0f ? -1 : (int)roundf(percent);
  if (level == ui.level && chargingState == ui.charging) return;
  ui.level = level;
  ui.charging = chargingState;

  if (level < 0) lv_label_set_text(ui.percent, "--%");
  else lv_label_set_text_fmt(ui.percent, "%d%%", level);
  int barLevel = level < 0 ? 0 : level;
  lv_obj_set_width(ui.fill, max(6, 114 * barLevel / 100));
  lv_label_set_text(ui.chipLabel, chargingState ? "CHARGING" : "ON BATTERY");
  if (ui.stormy) {
    lv_color_t chipColour = chargingState ? lvRgb(61, 214, 140) : lvRgb(90, 162, 255);
    lv_obj_set_style_bg_color(ui.chip, chipColour, 0);
    lv_obj_set_style_border_color(ui.chip, chipColour, 0);
    lv_obj_set_style_text_color(ui.chipLabel, chipColour, 0);
    lv_obj_set_style_bg_color(ui.fill, barLevel < 10 ? lvRgb(255, 77, 94)
                                     : barLevel < 20 ? lvRgb(245, 165, 36)
                                                     : lvRgb(61, 214, 140), 0);
  } else {
    const lv_color_t accent = lvRgb(0x21, 0x96, 0xF3);
    lv_obj_set_style_bg_color(ui.chip, chargingState ? accent : lvRgb(0x50, 0x50, 0x50), 0);
    lv_obj_set_style_bg_color(ui.fill, barLevel < 10 ? lvRgb(255, 69, 58)
                                     : barLevel < 20 ? lvRgb(245, 165, 36)
                                                     : accent, 0);
  }
}

// The battery summary at the top of the OMOTE Settings home - the OMOTE
// counterpart of the OpenRemote style's card: percentage, a state chip and a
// level bar, in the OMOTE palette (0x303030 card, 0x2196F3 accent, 0x505050
// track). Red and amber stay for a low battery because they carry meaning.
// Tapping it opens Settings > Battery.
void makeOmoteBatteryCard(int y) {
  const lv_color_t accent = lvRgb(0x21, 0x96, 0xF3);
  const lv_color_t grey = lvRgb(0x50, 0x50, 0x50);
  float percent = readBatteryPercent();
  int level = percent < 0.0f ? 0 : (int)roundf(percent);

  lv_obj_t *card = makeOmoteCard(content, y, 58);
  lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(card, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_bg_color(card, lvRgb(0x42, 0x42, 0x42), LV_STATE_PRESSED);
  lv_obj_add_event_cb(card, [](lv_event_t *e) { openSettingsView(SETTINGS_BATTERY); },
                      LV_EVENT_CLICKED, nullptr);
  addPhysicalNavFocusable(card);

  lv_obj_t *caption = makeLabel(card, "Remote battery", 14, 8, &lv_font_montserrat_10, textPrimary());
  lv_obj_set_style_text_opa(caption, LV_OPA_60, 0);
  char percentText[8];
  if (percent < 0.0f) strlcpy(percentText, "--%", sizeof(percentText));
  else snprintf(percentText, sizeof(percentText), "%d%%", level);
  lv_obj_t *percentLabel = makeLabel(card, percentText, 14, 22, &lv_font_montserrat_24, textPrimary());

  lv_color_t chipColour = chargingState ? accent : grey;
  lv_obj_t *chip = lv_obj_create(card);
  lv_obj_remove_style_all(chip);
  lv_obj_set_size(chip, 78, 16);
  lv_obj_set_pos(chip, 224 - 12 - 78, 8);
  lv_obj_set_style_radius(chip, 8, 0);
  lv_obj_set_style_bg_color(chip, chipColour, 0);
  lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *chipLabel = makeLabel(chip, chargingState ? "CHARGING" : "ON BATTERY", 0, 1,
                                  &lv_font_montserrat_10, lv_color_white());
  lv_obj_set_width(chipLabel, 78);
  lv_obj_set_style_text_align(chipLabel, LV_TEXT_ALIGN_CENTER, 0);

  lv_color_t barColour = level < 10 ? lvRgb(255, 69, 58)
                       : level < 20 ? lvRgb(245, 165, 36)
                                    : accent;
  lv_obj_t *track = lv_obj_create(card);
  lv_obj_remove_style_all(track);
  lv_obj_set_pos(track, 96, 36);
  lv_obj_set_size(track, 114, 6);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, grey, 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *fill = lv_obj_create(card);
  lv_obj_remove_style_all(fill);
  lv_obj_set_pos(fill, 96, 36);
  lv_obj_set_size(fill, max(6, 114 * level / 100), 6);
  lv_obj_set_style_radius(fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(fill, barColour, 0);
  lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(fill, LV_OBJ_FLAG_CLICKABLE);
  registerSettingsBatteryCard(card, percentLabel, fill, chip, chipLabel, false, percent);
}
