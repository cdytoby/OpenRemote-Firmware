#include "ui/button_test.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/settings/settings_navigation.h"
#include "ui/status_bar.h"

lv_obj_t *buttonTestPanel = nullptr;
lv_obj_t *buttonTestLabel = nullptr;
static unsigned long buttonTestFeedbackUntilMs = 0;
static bool buttonTestFeedbackActive = false;
bool buttonTestActive = false;
int8_t buttonTestHeldIndex = -1;
unsigned long buttonTestPulseUntilMs = 0;
unsigned long nextButtonTestRepeatMs = 0;
char buttonTestHeldName[24] = "";

// Button Test mode never transmits a real IR/BLE command (see buttonTestModeActive()
// and its two call sites in serviceKeypad(), which continue before any binding lookup
// or send). This paints the status pill green instead of applyCommandFeedbackStyle's
// red, so a test-mode press is visually unmistakable from a genuine transmit.
static void applyButtonTestFeedbackStyle(bool active) {
  lv_color_t green = lv_color_hex(0x30D158);
  lv_color_t idle = lv_color_white();
  if (statusPill && lv_obj_is_valid(statusPill)) {
    lv_obj_set_style_bg_color(statusPill, active ? lv_color_hex(0x0B3A1E) : lv_color_black(), 0);
    lv_obj_set_style_bg_opa(statusPill, active ? LV_OPA_COVER : (lv_opa_t)115, 0);
    lv_obj_set_style_border_color(statusPill, active ? green : idle, 0);
    lv_obj_set_style_border_opa(statusPill, active ? LV_OPA_COVER : (lv_opa_t)64, 0);
  }
  if (clockLabel && lv_obj_is_valid(clockLabel)) {
    lv_obj_set_style_text_color(clockLabel, active ? green : lv_color_white(), 0);
  }
  for (lv_obj_t *icon : {statusWifiIcon, statusBluetoothIcon}) {
    if (icon && lv_obj_is_valid(icon)) {
      lv_obj_set_style_text_color(icon, active ? green : lv_color_white(), 0);
    }
  }
  if (statusBattery && lv_obj_is_valid(statusBattery)) {
    lv_obj_set_style_border_color(statusBattery, active ? green : idle, 0);
  }
  if (batteryFill && lv_obj_is_valid(batteryFill)) {
    lv_obj_set_style_bg_color(batteryFill, active ? green : lv_color_make(166, 255, 184), 0);
  }
  if (statusBatteryTerminal && lv_obj_is_valid(statusBatteryTerminal)) {
    lv_obj_set_style_bg_color(statusBatteryTerminal, active ? green : lv_color_white(), 0);
  }
}

static void flashButtonTestFeedback() {
  buttonTestFeedbackUntilMs = millis() + 80UL;
  if (!buttonTestFeedbackActive) {
    buttonTestFeedbackActive = true;
    applyButtonTestFeedbackStyle(true);
  }
  lv_refr_now(nullptr);
}

void serviceButtonTestFeedback(unsigned long now) {
  if (!buttonTestFeedbackActive || (int32_t)(now - buttonTestFeedbackUntilMs) < 0) return;
  buttonTestFeedbackActive = false;
  applyButtonTestFeedbackStyle(false);
}

bool buttonTestModeActive() {
  return buttonTestActive && pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
         settingsView == SETTINGS_BUTTONS;
}

void setButtonTestVisual(bool pulsing, const char *name) {
  if (!buttonTestPanel || !lv_obj_is_valid(buttonTestPanel) ||
      !buttonTestLabel || !lv_obj_is_valid(buttonTestLabel)) return;
  lv_obj_set_style_bg_color(buttonTestPanel,
    pulsing ? lv_color_hex(0xA50016) : lv_color_hex(0x222327), 0);
  lv_obj_set_style_border_color(buttonTestPanel,
    pulsing ? lv_color_hex(0xFF453A) : lv_color_hex(0x36383E), 0);
  lv_obj_set_style_border_opa(buttonTestPanel,
    pulsing ? LV_OPA_COVER : LV_OPA_80, 0);
  lv_obj_set_style_text_color(buttonTestLabel,
    pulsing ? lv_color_white() : lv_color_hex(0x9696A0), 0);
  lv_label_set_text(buttonTestLabel,
    pulsing && name && name[0] ? name : "No button pressed");
}

static void pulseButtonTest() {
  if (!buttonTestModeActive() || buttonTestHeldIndex == -1) return;
  setButtonTestVisual(true, buttonTestHeldName);
  flashButtonTestFeedback();
  buttonTestPulseUntilMs = millis() + 80UL;
}

void beginButtonTest(int8_t index, const char *name) {
  buttonTestHeldIndex = index;
  strlcpy(buttonTestHeldName, name ? name : "Unknown", sizeof(buttonTestHeldName));
  nextButtonTestRepeatMs = millis() + physicalRepeatDelayMs;
  pulseButtonTest();
  lastWakeMs = millis();
}

void endButtonTest(int8_t index) {
  if (buttonTestHeldIndex != index) return;
  buttonTestHeldIndex = -1;
  buttonTestHeldName[0] = '\0';
  buttonTestPulseUntilMs = 0;
  nextButtonTestRepeatMs = 0;
  setButtonTestVisual(false);
  buttonTestFeedbackActive = false;
  buttonTestFeedbackUntilMs = 0;
  applyButtonTestFeedbackStyle(false);
  lv_refr_now(nullptr);
}

void serviceButtonTest(unsigned long now) {
  if (!buttonTestModeActive()) {
    if (buttonTestHeldIndex != -1) endButtonTest(buttonTestHeldIndex);
    return;
  }
  if (buttonTestPulseUntilMs && (int32_t)(now - buttonTestPulseUntilMs) >= 0) {
    buttonTestPulseUntilMs = 0;
    setButtonTestVisual(false);
  }
  if (buttonTestHeldIndex == -1 ||
      !(irRepeatEnabled || chromecastRepeatEnabled) ||
      (int32_t)(now - nextButtonTestRepeatMs) < 0) return;
  pulseButtonTest();
  nextButtonTestRepeatMs = now +
    (uint16_t)max(50, 1000 / (int)physicalRepeatRateHz);
}
