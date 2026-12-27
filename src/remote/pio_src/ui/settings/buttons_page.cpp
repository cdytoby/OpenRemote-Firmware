#include "ui/settings/buttons_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/backlight.h"
#include "power/display_sleep.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/button_test.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/scroll_safe_slider.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/switch_slider_styles.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

lv_obj_t *buttonValueLabels[3] = {nullptr, nullptr, nullptr};

static void buttonSliderEvent(lv_event_t *e) {
  int setting = (int)(intptr_t)lv_event_get_user_data(e);
  lv_obj_t *slider = lv_event_get_target(e);
  int value = lv_slider_get_value(slider);
  if (setting == 0) {
    value = constrain(value * 50,
      (int)BUTTON_REPEAT_DELAY_MIN_MS, (int)BUTTON_REPEAT_DELAY_MAX_MS);
    physicalRepeatDelayMs = value;
  } else if (setting == 1) {
    value = constrain(value, (int)BUTTON_REPEAT_RATE_MIN_HZ,
                      (int)BUTTON_REPEAT_RATE_MAX_HZ);
    physicalRepeatRateHz = value;
  } else {
    value = constrain(value, 0, 100);
    buttonBacklightBrightness = (uint8_t)value;
    buttonBacklight(!displaySleeping);
  }
  if (setting >= 0 && setting < 3 && buttonValueLabels[setting]) {
    char text[16];
    if (setting == 0) snprintf(text, sizeof(text), "%dms", value);
    else if (setting == 1) snprintf(text, sizeof(text), "%d/s", value);
    else snprintf(text, sizeof(text), "%d%%", value);
    lv_label_set_text(buttonValueLabels[setting], text);
  }
  // See displaySliderEvent()'s comment: LVGL's keypad indev never sends
  // RELEASED for anything but LV_KEY_ENTER, so a D-pad-adjusted slider
  // never reached this save at all without also checking for keypad origin.
  lv_indev_t *sliderActiveIndev = lv_indev_get_act();
  bool sliderKeypadDriven = sliderActiveIndev &&
    lv_indev_get_type(sliderActiveIndev) == LV_INDEV_TYPE_KEYPAD;
  if (lv_event_get_code(e) == LV_EVENT_RELEASED || sliderKeypadDriven) {
    saveSettings();
  }
  lastWakeMs = millis();
}

static void makeButtonTimingSlider(const char *label, int y, int minValue,
                                   int maxValue, int value, int setting,
                                   lv_obj_t *parent = nullptr, int x = 10, int width = 220,
                                   bool omoteStyle = false) {
  if (!parent) parent = content;
  makeLabel(parent, label, x, y, &lv_font_montserrat_12, textPrimary());
  char text[16];
  if (setting == 0) snprintf(text, sizeof(text), "%dms", value);
  else if (setting == 1) snprintf(text, sizeof(text), "%d/s", value);
  else snprintf(text, sizeof(text), "%d%%", value);
  lv_obj_t *number = makeLabel(parent, text, x + width - 44, y,
                               &lv_font_montserrat_12,
                               menuStyle == 0 ? lvRgb(90, 162, 255)
                                              : (omoteStyle ? lvRgb(0x21, 0x96, 0xF3) : lvRgb(95, 180, 255)));
  buttonValueLabels[setting] = number;
  lv_obj_set_width(number, 44);
  lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_t *slider = lv_slider_create(parent);
  lv_obj_set_pos(slider, x, y + 23);
  lv_obj_set_size(slider, width, menuStyle == 0 ? 8 : (omoteStyle ? 10 : 12));
  if (omoteStyle || menuStyle == 0) styleOmoteSlider(slider); else styleModernSlider(slider);
  addPhysicalNavFocusable(slider);
  int sliderValue = value;
  if (setting == 0) {
    lv_slider_set_range(slider, minValue / 50, maxValue / 50);
    sliderValue = value / 50;
  } else {
    lv_slider_set_range(slider, minValue, maxValue);
  }
  lv_slider_set_value(slider, sliderValue, LV_ANIM_OFF);
  attachScrollSafeSlider(slider, sliderValue);
  lv_obj_add_event_cb(slider, buttonSliderEvent, LV_EVENT_VALUE_CHANGED,
                      (void *)(intptr_t)setting);
  lv_obj_add_event_cb(slider, buttonSliderEvent, LV_EVENT_RELEASED,
                      (void *)(intptr_t)setting);
}

static void renderButtonsPageOmote() {
  // y=44, not 4 - clears the back button's (8,6)-(50,36) footprint.
  int y = 44;
  lv_obj_t *lightCard = makeOmoteCard(content, y, 52);
  makeButtonTimingSlider("Button backlight", 7, 0, 100, buttonBacklightBrightness,
                         2, lightCard, 14, 196, true);
  y += 52 + 12;

  const int repeatRowH = 48;
  lv_obj_t *repeatCard = makeOmoteCard(content, y, 2 * repeatRowH + 1);
  makeOmoteRow(repeatCard, "IR",
               irRepeatEnabled ? "Repeat while held" : "Send once per press",
               0, repeatRowH, &irRepeatEnabled);
  makeOmoteDivider(repeatCard, repeatRowH);
  makeOmoteRow(repeatCard, "Chromecast",
               chromecastRepeatEnabled ? "Repeat taps while held" : "Hold key until released",
               repeatRowH + 1, repeatRowH, &chromecastRepeatEnabled);
  y += 2 * repeatRowH + 1 + 12;

  if (irRepeatEnabled || chromecastRepeatEnabled) {
    lv_obj_t *timingCard = makeOmoteCard(content, y, 2 * 50 + 2);
    makeButtonTimingSlider("Delay before repeat", 8, BUTTON_REPEAT_DELAY_MIN_MS,
      BUTTON_REPEAT_DELAY_MAX_MS, physicalRepeatDelayMs, 0, timingCard, 14, 196, true);
    makeOmoteDivider(timingCard, 8 + 41 + 4);
    makeButtonTimingSlider("Repeat speed", 58, BUTTON_REPEAT_RATE_MIN_HZ,
      BUTTON_REPEAT_RATE_MAX_HZ, physicalRepeatRateHz, 1, timingCard, 14, 196, true);
    y += 2 * 50 + 2 + 12;
  }

  lv_obj_t *testCard = makeOmoteCard(content, y, 48);
  makeOmoteRow(testCard, "Test Button", "No commands are sent", 0, 48, &buttonTestActive);
  y += 48 + 12;

  buttonTestPanel = lv_obj_create(content);
  lv_obj_set_pos(buttonTestPanel, 8, y);
  lv_obj_set_size(buttonTestPanel, 224, 54);
  lv_obj_clear_flag(buttonTestPanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(buttonTestPanel, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_radius(buttonTestPanel, 8, 0);
  lv_obj_set_style_border_width(buttonTestPanel, 1, 0);
  buttonTestLabel = makeLabel(buttonTestPanel, "No button pressed", 0, 0,
                              &lv_font_montserrat_16, lvRgb(150, 150, 160));
  lv_obj_set_width(buttonTestLabel, 206);
  lv_obj_set_style_text_align(buttonTestLabel, LV_TEXT_ALIGN_CENTER, 0);
  // A fixed (8,13) position isn't actually centred in the panel - true
  // centring regardless of panel size/label height.
  lv_obj_center(buttonTestLabel);
  setButtonTestVisual(false);
}

void renderButtonsPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_pad_bottom(content, 18, 0);
  renderTopBar("Buttons", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderButtonsPageOmote();
}
