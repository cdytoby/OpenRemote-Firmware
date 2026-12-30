#include "ui/settings/debug_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/backlight.h"
#include "display/lcd_panel.h"
#include "power/display_sleep.h"
#include "power/restart_request.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/display_options.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static lv_obj_t *lcdRebootConfirmBox = nullptr;
static bool lcdRebootConfirmHard = false;

static void microphoneSourceDropdownEvent(lv_event_t *e) {
  microphoneTestAudioEnabled = lv_dropdown_get_selected(lv_event_get_target(e)) == 1;
  saveSettings();
  lastWakeMs = millis();
}

static void confirmDebugReboot(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED || !lcdRebootConfirmBox) return;
  const char *choice = lv_msgbox_get_active_btn_text(lcdRebootConfirmBox);
  bool confirmed = choice && strcmp(choice, "Reboot") == 0;
  lv_msgbox_close(lcdRebootConfirmBox);
  lcdRebootConfirmBox = nullptr;
  // Restore D-pad/OK navigation to the settings page underneath, regardless
  // of which button was chosen - this modal is the only thing that puts the
  // indev on physicalNavModalGroup, so closing it always means going back.
  if (physicalNavInputDevice && physicalNavGroup) {
    lv_indev_set_group(physicalNavInputDevice, physicalNavGroup);
  }
  if (!confirmed) return;
  if (lcdRebootConfirmHard) hardRestartPending = true;
  else restartPending = true;
}

void showDebugRebootConfirmation(bool hard) {
  if (lcdRebootConfirmBox) return;
  lcdRebootConfirmHard = hard;
  static const char *buttons[] = {"Reboot", "Cancel", ""};
  lcdRebootConfirmBox = lv_msgbox_create(
    lv_scr_act(), hard ? "Hard reboot?" : "Soft reboot?",
    hard ? "Reset the complete ESP32 digital system now?"
         : "Restart OpenRemote now?",
    buttons, false);
  lv_obj_set_width(lcdRebootConfirmBox, 220);
  lv_obj_center(lcdRebootConfirmBox);
  lv_obj_add_event_cb(lcdRebootConfirmBox, confirmDebugReboot,
                      LV_EVENT_VALUE_CHANGED, nullptr);
  // D-pad Left/Right already move between a focused btnmatrix's buttons and
  // OK/ENTER already activates the selected one - LVGL's own keypad handling
  // for this widget, no new key mapping needed. Swapped onto its own group
  // (not added to physicalNavGroup) so the settings page underneath isn't
  // also reachable while this is open - see physicalNavModalGroup's comment.
  if (physicalNavModalGroup) {
    lv_group_remove_all_objs(physicalNavModalGroup);
    lv_obj_t *buttonMatrix = findMsgboxButtonMatrix(lcdRebootConfirmBox);
    if (buttonMatrix) lv_group_add_obj(physicalNavModalGroup, buttonMatrix);
    if (physicalNavInputDevice) {
      lv_indev_set_group(physicalNavInputDevice, physicalNavModalGroup);
    }
  }
}

void debugRebootButtonEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  showDebugRebootConfirmation((bool)(uintptr_t)lv_event_get_user_data(e));
}

static void renderDebugPageOmote() {
  const int rowH = 48;
  const int calibRowH = 44;
  // y=44, not 4 - clears the back button's (8,6)-(50,36) footprint.
  int y = 44;

  lv_obj_t *togglesCard = makeOmoteCard(content, y, 3 * rowH + 2);
  makeOmoteRow(togglesCard, "Touch", "Live reticle, coordinates and trail", 0, rowH, &debugTouchEnabled);
  makeOmoteDivider(togglesCard, rowH);
  makeOmoteRow(togglesCard, "CPU / RAM", "Processor load and heap used/free", rowH + 1, rowH, &debugCpuRamEnabled);
  makeOmoteDivider(togglesCard, 2 * rowH + 1);
  makeOmoteRow(togglesCard, "FPS", "Display frames per second", 2 * rowH + 2, rowH, &debugFpsEnabled);
  y += 3 * rowH + 2 + 12;

  lv_obj_t *accelCard = makeOmoteCard(content, y, rowH);
  makeOmoteRow(accelCard, "Accelerometer", "Live X,Y,Z tilt samples", 0, rowH, &debugAccelerometerEnabled);
  y += rowH + 12;

  lv_obj_t *bleSleepCard = makeOmoteCard(content, y, rowH);
  makeOmoteRow(bleSleepCard, "Bluetooth Sleep", "On disconnects BLE - may pause casting",
              0, rowH, &bluetoothSleepEnabled);
  y += rowH + 12;

  lv_obj_t *micCard = makeOmoteCard(content, y, calibRowH);
  lv_obj_t *micDropdown = makeOmoteDropdownRow(micCard, "Microphone", 0, calibRowH, 104);
  lv_dropdown_set_options(micDropdown, "I2S Mic\nTest Only");
  lv_dropdown_set_selected(micDropdown, microphoneTestAudioEnabled ? 1 : 0);
  lv_obj_add_event_cb(micDropdown, microphoneSourceDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  y += calibRowH + 12;

  lv_obj_t *driverLabel = makeLabel(content, "Display driver (reboot required)", 8, y,
                                    &lv_font_montserrat_12, textPrimary());
  lv_obj_set_style_text_opa(driverLabel, LV_OPA_60, 0);
  y += 22;

  // One row taller than before: Invert Colours joins Module and LCD Driver
  // rather than being written silently by the module dropdown.
  // The clock is for both DMA drivers, but fixed on the ST-7789. Buffering and
  // Pressure are for LovyanGFX only.
  bool showClock = displayDriverChoice != DISPLAY_DRIVER_ARDUINO &&
                   displayModuleChoice != DISPLAY_MODULE_ST7789;
  bool showLovyanRows = displayDriverChoice == DISPLAY_DRIVER_LOVYAN;
  int driverRows = 3 + (showClock ? 1 : 0) + (showLovyanRows ? 2 : 0);
  lv_obj_t *driverCard = makeOmoteCard(content, y, driverRows * calibRowH + (driverRows - 1));
  lv_obj_t *moduleDropdown = makeOmoteDropdownRow(driverCard, "Module", 0, calibRowH, 112);
  lv_dropdown_set_options(moduleDropdown, "Adafruit\nBuyDisplay\nST-7789");
  lv_dropdown_set_selected(moduleDropdown, displayModuleChoice);
  lv_obj_add_event_cb(moduleDropdown, displayModuleDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);

  makeOmoteDivider(driverCard, calibRowH);
  makeOmoteRow(driverCard, "Invert Colours", "Flip the panel's colour polarity",
               calibRowH + 1, calibRowH, &displayInverted);

  makeOmoteDivider(driverCard, 2 * calibRowH + 1);
  lv_obj_t *driverDropdown = makeOmoteDropdownRow(driverCard, "LCD Driver", 2 * (calibRowH + 1), calibRowH, 112);
  lv_dropdown_set_options(driverDropdown, "LovyanGFX\nArduino_GFX\nArduino DMA");
  lv_dropdown_set_selected(driverDropdown, displayDriverChoice);
  lv_obj_add_event_cb(driverDropdown, displayDriverDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);

  int rowIndex = 3;
  if (showClock) {
    // The divider that separates this row from the one above belongs INSIDE the
    // check: left outside it drew a stray line where the hidden row used to be,
    // and pairing it with a second divider drew two when the row was shown.
    makeOmoteDivider(driverCard, rowIndex * (calibRowH + 1) - 1);
    lv_obj_t *freqDropdown = makeOmoteDropdownRow(driverCard, "LCD Clock", rowIndex * (calibRowH + 1), calibRowH, 112);
    lv_dropdown_set_options(freqDropdown, "40 MHz\n27 MHz\n20 MHz\n16 MHz\n10 MHz");
    static const uint32_t freqOptions[] = {40000000UL, 27000000UL, 20000000UL, 16000000UL, 10000000UL};
    uint16_t selectedFreqIndex = 0;
    for (uint16_t i = 0; i < 5; i++) if (freqOptions[i] == lcdFreqHz) { selectedFreqIndex = i; break; }
    lv_dropdown_set_selected(freqDropdown, selectedFreqIndex);
    lv_obj_add_event_cb(freqDropdown, lcdFreqDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    rowIndex++;
  }
  if (showLovyanRows) {
    makeOmoteDivider(driverCard, rowIndex * (calibRowH + 1) - 1);
    lv_obj_t *bufferDropdown = makeOmoteDropdownRow(driverCard, "Buffering", rowIndex * (calibRowH + 1), calibRowH, 112);
    lv_dropdown_set_options(bufferDropdown, "Single\nDouble");
    lv_dropdown_set_selected(bufferDropdown, lcdBufferMode ? 1 : 0);
    lv_obj_add_event_cb(bufferDropdown, lcdBufferDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    rowIndex++;

    makeOmoteDivider(driverCard, rowIndex * (calibRowH + 1) - 1);
    // "Drive Strength" doesn't fit next to a 112px dropdown at this row
    // width - shortened to "Pressure" per request (this is still the same
    // GPIO pad drive-strength setting, just a shorter label here).
    lv_obj_t *driveDropdown = makeOmoteDropdownRow(driverCard, "Pressure", rowIndex * (calibRowH + 1), calibRowH, 112);
    lv_dropdown_set_options(driveDropdown, "Weakest\nWeak\nDefault\nStrongest");
    lv_dropdown_set_selected(driveDropdown, lcdDriveStrength);
    lv_obj_add_event_cb(driveDropdown, lcdDriveStrengthDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
    rowIndex++;
  }
  y += driverRows * calibRowH + (driverRows - 1) + 12;

  lv_obj_t *pwmLabel = makeLabel(content, "Backlight PWM (applies immediately)", 8, y,
                                 &lv_font_montserrat_12, textPrimary());
  lv_obj_set_style_text_opa(pwmLabel, LV_OPA_60, 0);
  y += 22;
  lv_obj_t *pwmCard = makeOmoteCard(content, y, calibRowH);
  lv_obj_t *pwmDropdown = makeOmoteDropdownRow(pwmCard, "PWM", 0, calibRowH, 112);
  lv_dropdown_set_options(pwmDropdown, "640 Hz\n1 kHz\n5 kHz\n25 kHz");
  uint16_t pwmSelectedIndex = BACKLIGHT_PWM_OPTION_COUNT - 1;
  for (uint8_t i = 0; i < BACKLIGHT_PWM_OPTION_COUNT; i++) {
    if (BACKLIGHT_PWM_OPTIONS[i] == backlightPwmHz) { pwmSelectedIndex = i; break; }
  }
  lv_dropdown_set_selected(pwmDropdown, pwmSelectedIndex);
  lv_obj_add_event_cb(pwmDropdown, backlightPwmDropdownEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  y += calibRowH + 12;

  // The menu style choice moved to Settings > Display in 5.65.
  y += 8;

  lv_obj_t *softButton = makeOmoteButton(content, "Soft reboot", 8, y, 108, 42, lvRgb(0x50, 0x50, 0x50));
  lv_obj_t *hardButton = makeOmoteButton(content, "Hard reboot", 124, y, 108, 42, lvRgb(115, 38, 45));
  lv_obj_add_event_cb(softButton, debugRebootButtonEvent, LV_EVENT_CLICKED, (void *)(uintptr_t)false);
  lv_obj_add_event_cb(hardButton, debugRebootButtonEvent, LV_EVENT_CLICKED, (void *)(uintptr_t)true);
  addPhysicalNavFocusable(softButton);
  addPhysicalNavFocusable(hardButton);
}

void renderDebugPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_pad_bottom(content, 18, 0);
  renderTopBar("Debug", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderDebugPageOmote();
}
