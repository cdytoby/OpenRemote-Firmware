#include "ui/settings/setting_row.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "control/held_commands.h"
#include "display/lcd_panel.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/display_sleep.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/button_test.h"
#include "ui/debug_overlay.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/switch_slider_styles.h"

void switchEvent(lv_event_t *e) {
  bool *target = (bool *)lv_event_get_user_data(e);
  *target = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  if (target == &buttonTestActive) {
    endHeldIrCommand();
    buttonTestHeldIndex = -1;
    buttonTestHeldName[0] = '\0';
    buttonTestPulseUntilMs = 0;
    nextButtonTestRepeatMs = 0;
    setButtonTestVisual(false);
    lastWakeMs = millis();
    return;
  } else if (target == &wifiOn) {
    if (!wifiOn) {
      // Off means off: a clock or weather fetch switches wifiOn back on for
      // itself, which must not turn into a permanent connection.
      keepWifiConnected = false;
      stopNetworkStack();
    }
  } else if (target == &keepWifiConnected) {
    if (keepWifiConnected) networkShutdownAtMs = 0;
    else scheduleNetworkShutdown();   // Waits for the Wi-Fi page to be left.
  } else if (target == &bluetoothOn) {
    applyBluetoothState();
  } else if (target == &clockEnabled) {
    pendingUiRefresh = true;
  } else if (target == &clock24Hour) {
    pendingUiRefresh = true;
  } else if (target == &clockUseInternetTime) {
    // Any saved network is enough here, not specifically the one currently
    // "selected" (hasSelectedWifiProfile() - a user can have a network saved
    // without it being the active selection) and not wifiOn itself - Wi-Fi is
    // switched on automatically just to sync (see the Clock page's own
    // "Wi-Fi turns on only while time syncs" note).
    if (clockUseInternetTime && !hasAnyWifiProfile()) {
      clockUseInternetTime = false;
    } else if (clockUseInternetTime) {
      ensureSelectedWifiProfile();
    }
    applyClockMode();
    if (clockUseInternetTime) requestInternetTimeSync();
    pendingUiRefresh = settingsView == SETTINGS_CLOCK;
  } else if (target == &irRepeatEnabled ||
             target == &chromecastRepeatEnabled) {
    endHeldIrCommand();
    pendingUiRefresh = settingsView == SETTINGS_BUTTONS;
  } else if (target == &faceDownSleepEnabled) {
    faceDownSinceMs = 0;
  } else if (target == &debugSplitEnabled || target == &debugTouchEnabled ||
             target == &debugCpuRamEnabled ||
             target == &debugAccelerometerEnabled ||
             target == &debugFpsEnabled) {
    refreshDebugOverlayVisibility();
  } else if (target == &displayRgb666 || target == &displayInverted) {
    applyDisplayControllerSettings();
    lv_obj_invalidate(lv_scr_act());
    pendingUiRefresh = settingsView == SETTINGS_DISPLAY;
  }
  saveSettings();
}

lv_obj_t *makeSettingRow(const char *name, const char *sub, int y, bool *switchTarget,
                         lv_event_cb_t clickCallback,
                         lv_obj_t **nameLabelOut,
                         lv_obj_t **subLabelOut) {
  lv_obj_t *row = lv_obj_create(content);
  lv_obj_set_pos(row, 8, y);
  lv_obj_set_size(row, 224, 44);
  lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  if (clickCallback) {
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, clickCallback, LV_EVENT_CLICKED, nullptr);
  } else {
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
  }
  stylePanel(row, lvRgb(34, 35, 39), lvRgb(54, 56, 62));
  lv_obj_t *nameLabel = makeLabel(row, name, 8, 2, &lv_font_montserrat_16, textPrimary());
  lv_obj_t *subLabel = makeLabel(row, sub, 8, 24, &lv_font_montserrat_10, lvRgb(150, 150, 160));
  if (nameLabelOut) *nameLabelOut = nameLabel;
  if (subLabelOut) *subLabelOut = subLabel;

  if (switchTarget) {
    lv_obj_t *sw = lv_switch_create(row);
    lv_obj_set_size(sw, 38, 22);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -4, 0);
    styleModernSwitch(sw);
    if (*switchTarget) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, switchEvent, LV_EVENT_VALUE_CHANGED, switchTarget);
    addPhysicalNavFocusable(sw);
  } else if (clickCallback) {
    addPhysicalNavFocusable(row);
  }
  return row;
}
