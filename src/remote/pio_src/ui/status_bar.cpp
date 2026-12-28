#include "ui/status_bar.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_stack.h"
#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/brightness_panel.h"
#include "ui/page_ui.h"
#include "ui/top_bar.h"

static const uint16_t BATTERY_REFRESH_MS = 5000;
static const uint16_t CHARGE_ANIMATION_FILL_MS = 2200;

lv_obj_t *clockLabel = nullptr;
lv_obj_t *statusWifiIcon = nullptr;
lv_obj_t *statusBluetoothIcon = nullptr;
lv_obj_t *batteryFill = nullptr;
lv_obj_t *statusPill = nullptr;
lv_obj_t *statusBattery = nullptr;
lv_obj_t *statusBatteryTerminal = nullptr;

static bool statusWifiShown = false;

// Bright: a TV is connected. Dimmed: Bluetooth is on and waits for one.
enum StatusBluetooth : uint8_t { STATUS_BLE_OFF, STATUS_BLE_WAITING, STATUS_BLE_CONNECTED };

static StatusBluetooth statusBluetoothShown = STATUS_BLE_OFF;

// The extra pill width the Wi-Fi and Bluetooth symbols need. A 24-hour time
// leaves room for one inside the clock's own 54 px; "11:45 PM" fills them.
int statusPillExtraWidth() {
  int symbols = (statusWifiShown ? 16 : 0) +
                (statusBluetoothShown != STATUS_BLE_OFF ? 12 : 0);
  return clockEnabled && clock24Hour ? max(0, symbols - 16) : symbols;
}

void refreshStatusPill() {
  bool wifiConnected = WiFi.status() == WL_CONNECTED;
  StatusBluetooth bluetooth = !bleReady || bleSuspended ? STATUS_BLE_OFF
    : (bleConnected ? STATUS_BLE_CONNECTED : STATUS_BLE_WAITING);
  if (statusPill && (wifiConnected != statusWifiShown || bluetooth != statusBluetoothShown)) {
    statusWifiShown = wifiConnected;
    statusBluetoothShown = bluetooth;
    repositionStatusPill();
    layoutTopBarTitle();
  }
  static unsigned long lastClockRefreshMs = 0;
  static unsigned long lastBatteryRefreshMs = 0;
  static int16_t lastBatteryWidth = -1;
  static bool wasCharging = false;
  static lv_obj_t *lastBatteryObject = nullptr;
  unsigned long now = millis();
  bool clockNeedsInitialValue = clockLabel && strcmp(lv_label_get_text(clockLabel), "--:--") == 0;
  if (clockLabel && (clockNeedsInitialValue || lastClockRefreshMs == 0 ||
                     now - lastClockRefreshMs >= 1000)) {
    lastClockRefreshMs = now;
    char timeText[12];
    struct tm timeInfo;
    if (getLocalTime(&timeInfo, 5)) {
      strftime(timeText, sizeof(timeText), clock24Hour ? "%H:%M" : "%l:%M %p", &timeInfo);
      if (!clock24Hour && timeText[0] == ' ') {
        memmove(timeText, timeText + 1, strlen(timeText));
      }
    } else {
      snprintf(timeText, sizeof(timeText), "--:--");
    }
    if (strcmp(lv_label_get_text(clockLabel), timeText) != 0) {
      lv_label_set_text(clockLabel, timeText);
    }
  }

  if (batteryFill) {
    if (batteryFill != lastBatteryObject) {
      lastBatteryObject = batteryFill;
      lastBatteryWidth = -1;
      lastBatteryRefreshMs = 0;
    }
    bool charging = updateChargingState();
    int16_t requestedWidth = lastBatteryWidth;
    if (charging) {
      // Conventional charging loop: fill smoothly from empty to full, reset
      // once, then immediately begin the next empty-to-full pass.
      uint32_t phase = (now - chargingAnimationStartMs) % CHARGE_ANIMATION_FILL_MS;
      requestedWidth = 2 + (12UL * phase) / CHARGE_ANIMATION_FILL_MS;
    } else if (wasCharging || lastBatteryRefreshMs == 0 ||
               now - lastBatteryRefreshMs >= BATTERY_REFRESH_MS) {
      lastBatteryRefreshMs = now;
      float percent = readBatteryPercent();
      if (percent < 0.0f) percent = 0.0f;
      percent = constrain(percent, 0.0f, 100.0f);
      requestedWidth = max(2, (int)(13.0f * percent / 100.0f));
    }
    wasCharging = charging;
    if (requestedWidth != lastBatteryWidth || lv_obj_get_width(batteryFill) != requestedWidth) {
      lastBatteryWidth = requestedWidth;
      lv_obj_set_width(batteryFill, requestedWidth);
    }
  }
}

// Builds the status pill once; every later call is a no-op; only
// refreshStatusPill() ever touches its labels after that, so it never
// flickers between pages.
void ensureStatusPill() {
  if (statusPill) return;
  statusPill = lv_btn_create(topBar);
  lv_obj_t *pill = statusPill;
  lv_obj_set_style_radius(pill, 16, 0);
  lv_obj_set_style_bg_color(pill, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pill, (lv_opa_t)115, 0);
  lv_obj_set_style_border_color(pill, lv_color_white(), 0);
  lv_obj_set_style_border_opa(pill, (lv_opa_t)64, 0);
  lv_obj_set_style_border_width(pill, 1, 0);
  lv_obj_set_style_shadow_width(pill, 0, 0);
  lv_obj_set_style_color_filter_opa(pill, LV_OPA_TRANSP, LV_STATE_PRESSED);
  lv_obj_set_style_pad_all(pill, 0, 0);
  lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(pill, [](lv_event_t *e) { toggleBrightnessPanel(); }, LV_EVENT_CLICKED, nullptr);

  clockLabel = makeLabel(pill, "--:--", 4, 8, &lv_font_montserrat_12, textPrimary());
  lv_obj_set_width(clockLabel, 54);
  lv_obj_set_style_text_align(clockLabel, LV_TEXT_ALIGN_RIGHT, 0);
  statusWifiIcon = makeLabel(pill, LV_SYMBOL_WIFI, 5, 8, &lv_font_montserrat_12, textPrimary());
  statusBluetoothIcon = makeLabel(pill, LV_SYMBOL_BLUETOOTH, 5, 8, &lv_font_montserrat_12,
                                  textPrimary());

  lv_obj_t *battery = lv_obj_create(pill);
  statusBattery = battery;
  lv_obj_remove_style_all(battery);
  lv_obj_set_size(battery, 18, 12);
  lv_obj_set_style_radius(battery, 2, 0);
  lv_obj_set_style_border_color(battery, lv_color_white(), 0);
  lv_obj_set_style_border_opa(battery, LV_OPA_90, 0);
  lv_obj_set_style_border_width(battery, 1, 0);
  lv_obj_set_style_bg_opa(battery, LV_OPA_TRANSP, 0);

  batteryFill = lv_obj_create(battery);
  lv_obj_remove_style_all(batteryFill);
  lv_obj_set_pos(batteryFill, 2, 2);
  lv_obj_set_size(batteryFill, 11, 6);
  lv_obj_set_style_radius(batteryFill, 1, 0);
  lv_obj_set_style_bg_color(batteryFill, lvRgb(166, 255, 184), 0);
  lv_obj_set_style_bg_opa(batteryFill, LV_OPA_COVER, 0);

  lv_obj_t *terminal = lv_obj_create(pill);
  statusBatteryTerminal = terminal;
  lv_obj_remove_style_all(terminal);
  lv_obj_set_size(terminal, 2, 6);
  lv_obj_set_style_bg_color(terminal, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(terminal, LV_OPA_80, 0);

  // Sets every position above from clockEnabled, and positions the pill
  // itself - shared with repositionStatusPill() below, since a live change to
  // "Show clock" needs exactly the same layout this creation does.
  repositionStatusPill();
  refreshStatusPill();
}

// The pill's own layout, split out of ensureStatusPill() so a live toggle of
// "Show clock" (clockEnabled) can re-lay it out without rebuilding it -
// renderTopBar() below calls this on every page render, which is what
// applies the change the moment the setting's own page re-renders itself.
void repositionStatusPill() {
  if (!statusPill) return;
  // The right edge stays put; the symbols grow the pill to the left.
  const int extra = statusPillExtraWidth();
  lv_obj_set_pos(statusPill, (clockEnabled ? 138 : 196) - extra, 5);
  lv_obj_set_size(statusPill, (clockEnabled ? 96 : 38) + extra, 31);
  if (statusWifiIcon) {
    if (statusWifiShown) lv_obj_clear_flag(statusWifiIcon, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(statusWifiIcon, LV_OBJ_FLAG_HIDDEN);
  }
  if (statusBluetoothIcon) {
    lv_obj_set_x(statusBluetoothIcon, statusWifiShown ? 22 : 6);
    lv_obj_set_style_text_opa(statusBluetoothIcon,
      statusBluetoothShown == STATUS_BLE_CONNECTED ? LV_OPA_COVER : LV_OPA_40, 0);
    if (statusBluetoothShown != STATUS_BLE_OFF) {
      lv_obj_clear_flag(statusBluetoothIcon, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(statusBluetoothIcon, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (clockLabel) lv_obj_set_x(clockLabel, 4 + extra);
  if (clockLabel) lv_obj_add_flag(clockLabel, LV_OBJ_FLAG_HIDDEN);
  if (clockEnabled && clockLabel) lv_obj_clear_flag(clockLabel, LV_OBJ_FLAG_HIDDEN);
  if (statusBattery) lv_obj_set_pos(statusBattery, (clockEnabled ? 61 : 7) + extra, 9);
  if (statusBatteryTerminal) lv_obj_set_pos(statusBatteryTerminal, (clockEnabled ? 79 : 25) + extra, 12);
  // The percentage the brightness panel shows in the battery's place.
  if (brightnessBatteryLabel) lv_obj_set_x(brightnessBatteryLabel, (clockEnabled ? 59 : 4) + extra);
  if (brightnessBatteryUnderline) {
    lv_obj_set_x(brightnessBatteryUnderline, (clockEnabled ? 59 : 4) + 6 + extra);
  }
}
