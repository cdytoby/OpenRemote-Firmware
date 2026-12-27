#include "ui/settings/display_options.h"

#include <Arduino.h>
#include <lvgl.h>
#include <esp_rom_sys.h>

#include "display/backlight.h"
#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "display/panel_presets.h"
#include "power/display_sleep.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/page_strip.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/debug_page.h"
#include "ui/settings/settings_navigation.h"

// What the dropdown should show. An exact match wins; failing that the panel
// actually fitted is the more useful thing to display than an arbitrary first
// entry, because the module is the part the user recognises.
uint8_t lcdPanelDropdownSelection() {
  int8_t exact = currentLcdPanelPresetIndex();
  if (exact >= 0) return (uint8_t)exact;
  for (uint8_t i = 0; i < LCD_PANEL_PRESET_COUNT; i++) {
    if (LCD_PANEL_PRESETS[i].module == displayModuleChoice) return i;
  }
  return LCD_PANEL_ADAFRUIT;
}

static lv_obj_t *lcdPanelConfirmBox = nullptr;
static uint8_t lcdPanelPendingPreset = 0;

/*
  Nothing is written until Reboot is pressed.

  This is the opposite of how the Debug page's own dropdowns work - those save
  to Preferences the instant they change and only then ask about rebooting, so
  Cancel there leaves the new value stored and it takes effect at the next
  reboot anyway. Cancel here must genuinely change nothing, so the choice is
  held in lcdPanelPendingPreset and the dropdown is put back where it was.
*/
static void confirmLcdPanelChange(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED || !lcdPanelConfirmBox) return;
  const char *choice = lv_msgbox_get_active_btn_text(lcdPanelConfirmBox);
  bool confirmed = choice && strcmp(choice, "Reboot") == 0;
  lv_msgbox_close(lcdPanelConfirmBox);
  lcdPanelConfirmBox = nullptr;
  if (physicalNavInputDevice && physicalNavGroup) {
    lv_indev_set_group(physicalNavInputDevice, physicalNavGroup);
  }
  if (!confirmed) {
    // Rebuild the page rather than reaching back for the dropdown object. Every
    // settings screen is recreated from scratch on each visit, so a pointer
    // held across this modal can name a widget LVGL has already freed. Nothing
    // was written, so the rebuild re-reads the unchanged settings and puts the
    // selection back on its own.
    pendingUiRefresh = settingsView == SETTINGS_DISPLAY;
    Serial.println("LCD Panel: change cancelled, nothing written");
    return;
  }
  bool lovyanRunning = activeDisplayDriver == 0;
  applyDisplayPanelPreset(LCD_PANEL_PRESETS[lcdPanelPendingPreset]);
  Serial.flush();
  if (lovyanRunning) tft.waitDMA();
  delay(100);
  esp_rom_software_reset_system();
  while (true) delay(1000);
}

void lcdPanelDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  if (lcdPanelConfirmBox) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  if (selected >= LCD_PANEL_PRESET_COUNT) return;
  lcdPanelPendingPreset = (uint8_t)selected;
  lastWakeMs = millis();

  const DisplayPanelPreset &preset = LCD_PANEL_PRESETS[selected];
  static char message[176];
  snprintf(message, sizeof(message),
           "Apply the %s settings and restart now?\n\n"
           "Invert %s, %s, %luMHz, %s buffered.",
           preset.name, preset.invert ? "on" : "off",
           preset.driver == 0 ? "LovyanGFX" : "Arduino_GFX",
           (unsigned long)(preset.busHz / 1000000UL),
           preset.bufferMode ? "double" : "single");
  static const char *buttons[] = {"Reboot", "Cancel", ""};
  lcdPanelConfirmBox = lv_msgbox_create(lv_scr_act(), "Change LCD panel?",
                                        message, buttons, false);
  lv_obj_set_width(lcdPanelConfirmBox, 220);
  lv_obj_center(lcdPanelConfirmBox);
  lv_obj_add_event_cb(lcdPanelConfirmBox, confirmLcdPanelChange,
                      LV_EVENT_VALUE_CHANGED, nullptr);
  // Same modal group handling as showDebugRebootConfirmation(), so D-pad and OK
  // reach the dialog's buttons and not the page behind it.
  if (physicalNavModalGroup) {
    lv_group_remove_all_objs(physicalNavModalGroup);
    lv_obj_t *buttonMatrix = findMsgboxButtonMatrix(lcdPanelConfirmBox);
    if (buttonMatrix) lv_group_add_obj(physicalNavModalGroup, buttonMatrix);
    if (physicalNavInputDevice) {
      lv_indev_set_group(physicalNavInputDevice, physicalNavModalGroup);
    }
  }
}

// LCD driver, clock and buffering choices only take effect at boot (the
// display bus is configured once in setup()), so each of the three writes
// its choice immediately and then prompts for the same hard-
// reboot confirmation used by the existing reboot buttons below.
void displayModuleDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  displayModuleChoice = (uint8_t)selected;
  // Colour inversion is no longer forced from here. It used to be set as a
  // side effect of the module choice, because BuyDisplay's ST7789 panel driven
  // by the ILI9341 driver came out inverted and this cancelled it. With a real
  // ST7789 driver that compensation is wrong, and silently rewriting a setting
  // the user can also change themselves made the two disagree. Invert Colours
  // is its own switch on this page now and nothing else touches it.
  // The clock is left alone. effectiveLcdBusHz() enforces the ST7789's 20MHz
  // ceiling wherever the bus is started, and the user's own choice comes back
  // if they switch to a panel that can use it.
  saveSettings();
  lastWakeMs = millis();
  showDebugRebootConfirmation(true);
}

void displayDriverDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  displayDriverChoice = (uint8_t)selected;
  saveSettings();
  lastWakeMs = millis();
  showDebugRebootConfirmation(true);
}

void lcdFreqDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  static const uint32_t options[] = {40000000UL, 27000000UL, 20000000UL, 16000000UL, 10000000UL};
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  if (selected >= 5) return;
  // Refused outright on an ST7789. The row below is locked and disabled, so
  // this is only reachable via physical navigation or a stale screen - but a
  // setting that bricks the display until it is found again is worth blocking
  // in more than one place.
  if (displayModuleChoice == DISPLAY_MODULE_ST7789 && options[selected] > ST7789_BUS_HZ) return;
  lcdFreqHz = options[selected];
  saveSettings();
  lastWakeMs = millis();
  showDebugRebootConfirmation(true);
}

void lcdBufferDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  lcdBufferMode = (uint8_t)selected;
  saveSettings();
  lastWakeMs = millis();
  showDebugRebootConfirmation(true);
}

void lcdDriveStrengthDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  if (selected > 3) return;
  lcdDriveStrength = (uint8_t)selected;
  saveSettings();
  lastWakeMs = millis();
  showDebugRebootConfirmation(true);
}

// Unlike the LCD driver/clock/buffer options, this retunes the live LEDC
// timer, so it applies instantly and can be A/B tested against the touch
// debug overlay without a reboot between frequencies.
void backlightPwmDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  if (selected >= BACKLIGHT_PWM_OPTION_COUNT) return;
  backlightPwmHz = BACKLIGHT_PWM_OPTIONS[selected];
  saveSettings();
  applyBacklightPwmFrequency();
  lastWakeMs = millis();
}

// Menu Style is a pure rendering choice (menuStyle global, read live by every
// render*Page() function), unlike the driver options above - no reboot, just
// a UI refresh so the current page redraws in the new style immediately.
void menuStyleDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  menuStyle = (uint8_t)selected;
  saveSettings();
  lastWakeMs = millis();
  pendingUiRefresh = true;
}

// Like the menu style, a pure behaviour choice: no reboot and no redraw. The
// strip's finger scrolling is switched on or off to match.
void pageSwipeStyleDropdownEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(e));
  pageSwipeStyle = selected < PAGE_SWIPE_STYLE_COUNT ? (uint8_t)selected : (uint8_t)PAGE_SWIPE_GLIDE;
  configurePageStripDirections();
  saveSettings();
  lastWakeMs = millis();
  Serial.printf("Page swipe: %s\n",
                pageSwipeStyle == PAGE_SWIPE_NONE ? "None" :
                pageSwipeStyle == PAGE_SWIPE_SNAP ? "Snap" :
                pageSwipeStyle == PAGE_SWIPE_STACK ? "Stack" :
                pageSwipeStyle == PAGE_SWIPE_FADE ? "Fade" : "Glide");
}
