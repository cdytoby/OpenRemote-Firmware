#include "ui/settings/display_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/backlight.h"
#include "display/display_flush.h"
#include "power/deep_sleep.h"
#include "power/display_sleep.h"
#include "sensors/accelerometer.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/scroll_safe_slider.h"
#include "ui/settings/display_options.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/stormy_rows.h"
#include "ui/settings/switch_slider_styles.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

lv_obj_t *stormyWakeDropdown = nullptr;   // Stormy Display page's Wake dropdown

lv_obj_t *displayValueLabels[7] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};

static const char *PAGE_SWIPE_STYLE_OPTIONS = "Glide\nNone\nSnap\nStack\nFade";

static void displaySliderEvent(lv_event_t *e) {
  int setting = (int)(intptr_t)lv_event_get_user_data(e);
  int value = lv_slider_get_value(lv_event_get_target(e));
  if (setting == 0) {
    brightness = value;
    applyBrightness();
  } else if (setting == 1) {
    timeoutSeconds = value;
  } else if (setting == 2) {
    deepSleepMinutes = deepSleepMinutesForIndex(value);
    value = deepSleepMinutes;
  } else if (setting == 3) {
    wakeSensitivity = constrain(value, 1, 100);
    raiseToWake = true;
    value = wakeSensitivity;
  } else if (setting == 4) {
    displayGamma = constrain(value, 50, 250);
    value = displayGamma;
  } else if (setting == 5) {
    displaySaturation = constrain(value, 0, 200);
    value = displaySaturation;
  } else if (setting == 6) {
    // 10 ms steps: finer than anyone can feel, and a round number to read.
    pageSwipeMs = constrain((value + 5) / 10 * 10, (int)PAGE_SWIPE_MS_MIN, (int)PAGE_SWIPE_MS_MAX);
    value = pageSwipeMs;
  }
  if (setting >= 0 && setting < 7 && displayValueLabels[setting]) {
    char valueText[12];
    if (setting == 4) snprintf(valueText, sizeof(valueText), "%.2f", value / 100.0f);
    else if (setting == 2) snprintf(valueText, sizeof(valueText), "%dmin", value);
    else if (setting == 3) snprintf(valueText, sizeof(valueText), "%udeg", motionWakeAngleDegrees());
    else if (setting == 6) snprintf(valueText, sizeof(valueText), "%dms", value);
    else snprintf(valueText, sizeof(valueText), "%d%s", value, setting == 1 ? "s" : "%");
    lv_label_set_text(displayValueLabels[setting], valueText);
  }
  // A touch drag fires VALUE_CHANGED continuously and only RELEASED once,
  // when the finger lifts - committing (LUT rebuild, save) on every
  // VALUE_CHANGED there would rebuild the gamma LUT dozens of times per
  // drag for no benefit. A D-pad Left/Right press has no such stream: each
  // press is already one complete, atomic adjustment, and LVGL's keypad
  // indev never sends RELEASED for anything but LV_KEY_ENTER (confirmed in
  // indev_keypad_proc - only ENTER's release branch sends it), so a
  // keypad-driven gamma/saturation change was visibly moving the number
  // label but never actually reaching rebuildDisplayColourLut() or
  // saveSettings() at all - not applied, and not even persisted.
  lv_indev_t *sliderActiveIndev = lv_indev_get_act();
  bool sliderKeypadDriven = sliderActiveIndev &&
    lv_indev_get_type(sliderActiveIndev) == LV_INDEV_TYPE_KEYPAD;
  if (lv_event_get_code(e) == LV_EVENT_RELEASED || sliderKeypadDriven) {
    if (setting == 4 || setting == 5) {
      rebuildDisplayColourLut();
      lv_obj_invalidate(lv_scr_act());
    }
    saveSettings();
  }
  lastWakeMs = millis();
}

static void makeDisplaySlider(const char *label, int y, int minValue, int maxValue, int value, int setting,
                              lv_obj_t *parent = nullptr, int x = 10, int width = 220,
                              bool omoteStyle = false) {
  if (!parent) parent = content;
  makeLabel(parent, label, x, y, &lv_font_montserrat_12, textPrimary());
  char valueText[12];
  if (setting == 4) snprintf(valueText, sizeof(valueText), "%.2f", value / 100.0f);
  else if (setting == 2) snprintf(valueText, sizeof(valueText), "%dmin", value);
  else if (setting == 3) snprintf(valueText, sizeof(valueText), "%udeg", motionWakeAngleDegrees());
  else if (setting == 6) snprintf(valueText, sizeof(valueText), "%dms", value);
  else snprintf(valueText, sizeof(valueText), "%d%s", value, setting == 1 ? "s" : "%");
  // OpenRemote_2.0's real accent colour (0x2196F3, LVGL default theme blue)
  // in Omote mode instead of the OpenRemote-style page's own lighter blue.
  // Stormy wins over the OMOTE flag: Stormy pages reuse the OMOTE layouts.
  bool stormy = menuStyle == 0;
  // 46, not 38: "800ms" is the widest value any of these shows.
  lv_obj_t *number = makeLabel(parent, valueText, x + width - 46, y, &lv_font_montserrat_12,
                                stormy ? lvRgb(90, 162, 255)
                                       : (omoteStyle ? lvRgb(0x21, 0x96, 0xF3) : lvRgb(95, 180, 255)));
  displayValueLabels[setting] = number;
  lv_obj_set_width(number, 46);
  lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_t *slider = lv_slider_create(parent);
  // Two pixels lower in Stormy, so its 26px knob clears the label above.
  lv_obj_set_pos(slider, x, y + (stormy ? 25 : 23));
  // OpenRemote_2.0's sliders are 10px tall (lv_obj_set_size(slider, lv_pct(66), 10));
  // the OpenRemote-style page keeps its own 12px.
  lv_obj_set_size(slider, width, stormy ? 8 : (omoteStyle ? 10 : 12));
  if (stormy) styleStormySlider(slider);
  else if (omoteStyle) styleOmoteSlider(slider);
  else styleModernSlider(slider);
  addPhysicalNavFocusable(slider);
  if (setting == 2) {
    uint8_t index = deepSleepSliderIndex(value);
    lv_slider_set_range(slider, 0, 6);
    lv_slider_set_value(slider, index, LV_ANIM_OFF);
    attachScrollSafeSlider(slider, index);
  } else {
    lv_slider_set_range(slider, minValue, maxValue);
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    attachScrollSafeSlider(slider, value);
  }
  lv_obj_add_event_cb(slider, displaySliderEvent, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)setting);
  lv_obj_add_event_cb(slider, displaySliderEvent, LV_EVENT_RELEASED, (void *)(intptr_t)setting);
}

static void wakeModeDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  wakeMode = selected == 1 ? WAKE_MODE_BUTTON : WAKE_MODE_MOTION;
  lastWakeMs = millis();
  saveSettings();
}

static void renderDisplayPageOmote() {
  // Row stride for a label+slider block, and how far below the row's start
  // the padded slider knob's bottom edge actually reaches (23px down to the
  // track, +6 track half-height, +12 knob radius from styleModernSlider's
  // default 6px knob padding = 41). Dividers must sit below that offset or
  // the knob's rounded bottom edge gets sliced by the divider line.
  const int sliderH = 50;
  const int sliderKnobBottom = 41;
  const int rowH = 48;
  int y = 44;

  lv_obj_t *screenCard = makeOmoteCard(content, y, 3 * sliderH + 2);
  makeDisplaySlider("Brightness", 8, 5, 100, brightness, 0, screenCard, 14, 196, true);
  makeOmoteDivider(screenCard, 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Gamma", sliderH + 8, 50, 250, displayGamma, 4, screenCard, 14, 196, true);
  makeOmoteDivider(screenCard, sliderH + 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Saturation", sliderH * 2 + 8, 0, 200, displaySaturation, 5, screenCard, 14, 196, true);
  y += 3 * sliderH + 2 + 12;

  lv_obj_t *sleepCard = makeOmoteCard(content, y, 3 * sliderH + 2);
  makeDisplaySlider("Sleep timer", 8, 5, 120, timeoutSeconds, 1, sleepCard, 14, 196, true);
  makeOmoteDivider(sleepCard, 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Deep Sleep", sliderH + 8, 1, 30, deepSleepMinutes, 2, sleepCard, 14, 196, true);
  makeOmoteDivider(sleepCard, sliderH + 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Motion sensitivity", sliderH * 2 + 8, 1, 100, wakeSensitivity, 3, sleepCard, 14, 196, true);
  y += 3 * sliderH + 2 + 12;

  lv_obj_t *optionsCard = makeOmoteCard(content, y, 4 * rowH + 3);
  lv_obj_t *wakeDropdown = makeOmoteDropdownRow(optionsCard, "Wake", 0, rowH, 108);
  lv_dropdown_set_options(wakeDropdown, "Motion\nButton");
  lv_dropdown_set_selected(wakeDropdown, wakeMode == WAKE_MODE_BUTTON ? 1 : 0);
  lv_obj_add_event_cb(wakeDropdown, wakeModeDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  makeOmoteDivider(optionsCard, rowH);
  makeOmoteRow(optionsCard, "Face-down sleep", "Sleep when screen faces down",
               rowH + 1, rowH, &faceDownSleepEnabled);
  makeOmoteDivider(optionsCard, 2 * rowH + 1);
  makeOmoteRow(optionsCard, "Colour Depth", displayRgb666 ? "RGB666 panel transfer" : "RGB565 panel transfer", 2 * rowH + 2, rowH, &displayRgb666);
  makeOmoteDivider(optionsCard, 3 * rowH + 2);
  // Sets the whole panel configuration in one go, so the six individual
  // controls on Settings > Debug are not the only way to change a panel - which
  // matters now that Debug is hidden by default.
  lv_obj_t *panelDropdown = makeOmoteDropdownRow(optionsCard, "LCD",
                                                 3 * rowH + 3, rowH, 150);
  lv_dropdown_set_options(panelDropdown,
                          "Adafruit\nBuyDisplay-ILI9341\nBuyDisplay-ST7789V");
  lv_dropdown_set_selected(panelDropdown, lcdPanelDropdownSelection());
  lv_obj_add_event_cb(panelDropdown, lcdPanelDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  y += 4 * rowH + 3 + 12;

  // Menu style, moved here from Settings > Debug in 5.65. Labelled just
  // "Menu" so the dropdown has room; the explanation above is unchanged.
  lv_obj_t *menuLabel = makeLabel(content, "Menu and page swipe (apply immediately)", 8, y,
                                  &lv_font_montserrat_12, textPrimary());
  lv_obj_set_style_text_opa(menuLabel, LV_OPA_60, 0);
  y += 22;
  lv_obj_t *menuCard = makeOmoteCard(content, y, 2 * rowH + 2 + sliderH);
  lv_obj_t *menuDropdown = makeOmoteDropdownRow(menuCard, "Menu", 0, rowH, 150);
  lv_dropdown_set_options(menuDropdown, "OpenRemote\nOMOTE");
  lv_dropdown_set_selected(menuDropdown, menuStyle == 1 ? 1 : 0);
  lv_obj_add_event_cb(menuDropdown, menuStyleDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  makeOmoteDivider(menuCard, rowH);
  // 96, not the Menu row's 150: the style names are short, and at 150 the
  // dropdown covered the "Page swipe" label.
  lv_obj_t *swipeDropdown = makeOmoteDropdownRow(menuCard, "Page swipe", rowH + 1, rowH, 96);
  lv_dropdown_set_options(swipeDropdown, PAGE_SWIPE_STYLE_OPTIONS);
  lv_dropdown_set_selected(swipeDropdown, pageSwipeStyle);
  lv_obj_add_event_cb(swipeDropdown, pageSwipeStyleDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  makeOmoteDivider(menuCard, 2 * rowH + 1);
  makeDisplaySlider("Swipe time", 2 * rowH + 2 + 8, PAGE_SWIPE_MS_MIN,
                    PAGE_SWIPE_MS_MAX, pageSwipeMs, 6, menuCard, 14, 196, true);
}

static void renderDisplayPageStormy() {
  applyStormyBackground();
  // Same slider stride as the OMOTE page. The Stormy knob is 26px (8px track
  // plus 9px knob pad each side) on a track 25px below the row start, so its
  // bottom edge sits 42px down; dividers go below that so they never slice it.
  const int sliderH = 50;
  const int sliderKnobBottom = 42;
  const int rowH = 48;
  int y = 44;   // clears the back button at (8,6)-(50,36)

  makeStormySection(content, "Screen", y);
  y += 20;
  lv_obj_t *screenCard = makeStormyCard(content, y, 3 * sliderH + 2);
  makeDisplaySlider("Brightness", 8, 5, 100, brightness, 0, screenCard, 14, 194, false);
  makeStormyDivider(screenCard, 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Gamma", sliderH + 8, 50, 250, displayGamma, 4, screenCard, 14, 194, false);
  makeStormyDivider(screenCard, sliderH + 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Saturation", sliderH * 2 + 8, 0, 200, displaySaturation, 5, screenCard, 14, 194, false);
  y += 3 * sliderH + 2 + 12;

  makeStormySection(content, "Sleep & wake", y);
  y += 20;
  lv_obj_t *sleepCard = makeStormyCard(content, y, 3 * sliderH + 2);
  makeDisplaySlider("Sleep timer", 8, 5, 120, timeoutSeconds, 1, sleepCard, 14, 194, false);
  makeStormyDivider(sleepCard, 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Deep Sleep", sliderH + 8, 1, 30, deepSleepMinutes, 2, sleepCard, 14, 194, false);
  makeStormyDivider(sleepCard, sliderH + 8 + sliderKnobBottom + 4);
  makeDisplaySlider("Motion sensitivity", sliderH * 2 + 8, 1, 100, wakeSensitivity, 3, sleepCard, 14, 194, false);
  y += 3 * sliderH + 2 + 12;

  makeStormySection(content, "Panel", y);
  y += 20;
  lv_obj_t *panelCard = makeStormyCard(content, y, 4 * rowH + 3);
  lv_obj_t *wakeDropdown = makeStormyDropdownRow(panelCard, "Wake", 0, rowH, 108);
  lv_dropdown_set_options(wakeDropdown, "Motion\nButton");
  lv_dropdown_set_selected(wakeDropdown, wakeMode == WAKE_MODE_BUTTON ? 1 : 0);
  lv_obj_add_event_cb(wakeDropdown, wakeModeDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  stormyWakeDropdown = wakeDropdown;
  makeStormyDivider(panelCard, rowH);
  makeStormyRow(panelCard, "Face-down sleep", "Sleep when screen faces down",
                nullptr, rowH + 1, rowH, &faceDownSleepEnabled, nullptr);
  makeStormyDivider(panelCard, 2 * rowH + 1);
  makeStormyRow(panelCard, "Colour Depth", displayRgb666 ? "RGB666 panel transfer" : "RGB565 panel transfer",
                nullptr, 2 * rowH + 2, rowH, &displayRgb666, nullptr);
  makeStormyDivider(panelCard, 3 * rowH + 2);
  // 164, not OMOTE's 150: the pill's wider padding otherwise runs
  // "BuyDisplay-ILI9341" into the chevron.
  lv_obj_t *panelDropdown = makeStormyDropdownRow(panelCard, "LCD", 3 * rowH + 3, rowH, 164);
  lv_dropdown_set_options(panelDropdown, "Adafruit\nBuyDisplay-ILI9341\nBuyDisplay-ST7789V");
  lv_dropdown_set_selected(panelDropdown, lcdPanelDropdownSelection());
  lv_obj_add_event_cb(panelDropdown, lcdPanelDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  y += 4 * rowH + 3 + 12;

  // Menu style, moved here from Settings > Debug in 5.65. Labelled just
  // "Menu" so the dropdown has room; the explanation above is unchanged.
  makeLabel(content, "Menu and page swipe (apply immediately)", 12, y, &lv_font_montserrat_12,
            lvRgb(142, 155, 180));
  y += 20;
  lv_obj_t *menuCard = makeStormyCard(content, y, 2 * rowH + 2 + sliderH);
  lv_obj_t *menuDropdown = makeStormyDropdownRow(menuCard, "Menu", 0, rowH, 150);
  lv_dropdown_set_options(menuDropdown, "OpenRemote\nOMOTE");
  lv_dropdown_set_selected(menuDropdown, menuStyle == 1 ? 1 : 0);
  lv_obj_add_event_cb(menuDropdown, menuStyleDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  makeStormyDivider(menuCard, rowH);
  // 96, not the Menu row's 150: the style names are short, and at 150 the
  // dropdown covered the "Page swipe" label.
  lv_obj_t *swipeDropdown = makeStormyDropdownRow(menuCard, "Page swipe", rowH + 1, rowH, 96);
  lv_dropdown_set_options(swipeDropdown, PAGE_SWIPE_STYLE_OPTIONS);
  lv_dropdown_set_selected(swipeDropdown, pageSwipeStyle);
  lv_obj_add_event_cb(swipeDropdown, pageSwipeStyleDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  makeStormyDivider(menuCard, 2 * rowH + 1);
  makeDisplaySlider("Swipe time", 2 * rowH + 2 + 8, PAGE_SWIPE_MS_MIN,
                    PAGE_SWIPE_MS_MAX, pageSwipeMs, 6, menuCard, 14, 194, false);
}

void renderDisplayPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_pad_bottom(content, 14, 0);
  renderTopBar("Display", false);
  renderSettingsBackButton();
  if (menuStyle == 0) {
    renderDisplayPageStormy();
    return;
  }
  // OMOTE layouts, drawn Stormy in style 2
  renderDisplayPageOmote();
}
