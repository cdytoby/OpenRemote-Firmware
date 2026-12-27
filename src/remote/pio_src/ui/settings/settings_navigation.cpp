#include "ui/settings/settings_navigation.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "bluetooth/bluetooth_stack.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/button_test.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/about_page.h"
#include "ui/settings/backup_page.h"
#include "ui/settings/battery_page.h"
#include "ui/settings/bluetooth_page.h"
#include "ui/settings/buttons_page.h"
#include "ui/settings/clock_page.h"
#include "ui/settings/debug_page.h"
#include "ui/settings/display_page.h"
#include "ui/settings/home_page.h"
#include "ui/settings/settings_transition.h"
#include "ui/settings/stormy_rows.h"
#include "ui/settings/wifi_page.h"
#include "ui/settings/wifi_password_page.h"
#include "ui/settings/wifi_qr_page.h"
#include "usb/usb_serial.h"
#include "web/web_server.h"

SettingsView settingsView = SETTINGS_HOME;

void openSettingsView(SettingsView view) {
  if (view == SETTINGS_WIFI_QR && usbSdTransferActive()) {
    Serial.println("WebConfig QR: ignored, a USB transfer is in progress");
    return;
  }
  bool leavingQrPage = settingsView == SETTINGS_WIFI_QR && view != SETTINGS_WIFI_QR;
  bool enteringQrPage = settingsView != SETTINGS_WIFI_QR && view == SETTINGS_WIFI_QR;
  bool enteringWifiPage = settingsView != SETTINGS_WIFI && view == SETTINGS_WIFI;
  bool bluetoothPageChange = (settingsView == SETTINGS_BLUETOOTH) != (view == SETTINGS_BLUETOOTH);
  if (view == SETTINGS_WIFI_QR) {
    Serial.printf("openSettingsView: -> WIFI_QR, was=%d enteringQrPage=%d wifiOn=%d hasSelectedWifiProfile=%d\n",
                  (int)settingsView, (int)enteringQrPage, (int)wifiOn, (int)hasSelectedWifiProfile());
  }
  bool keepingStationForWifi = view == SETTINGS_WIFI ||
                               view == SETTINGS_WIFI_PASSWORD;
  if (settingsView == SETTINGS_BUTTONS && view != SETTINGS_BUTTONS) {
    if (buttonTestHeldIndex != -1) endButtonTest(buttonTestHeldIndex);
    buttonTestActive = false;
  }
  if (leavingQrPage) {
    stationFallbackToSetupAp = false;
    wifiConnectPending = false;
    webConfigPausedBle = false;
    webServerStartFailed = false;
    endWebServer(1000UL);
  }
  // Omote menu style only: flag a real navigation so renderCurrentPage() can
  // push/pop-slide instead of instantly swapping content. Going to the home
  // list is always "back"; anything else is "forward", matching a single-
  // level iOS-style push (there's no deeper hierarchy to walk here).
  if (menuStyle == 1 && view != settingsView) {
    pendingSettingsSlideDirection = (view == SETTINGS_HOME) ? -1 : 1;
  }
  settingsView = view;
  if (leavingQrPage && !keepingStationForWifi) scheduleNetworkShutdown(50UL);
  if (leavingQrPage || (bluetoothPageChange && !enteringQrPage)) applyBluetoothState();
  if (enteringWifiPage && wifiOn && hasSelectedWifiProfile()) {
    networkShutdownAtMs = 0;
    startNetworkStack();
    if (WiFi.status() != WL_CONNECTED && !wifiConnectPending) {
      wifiConnectPending = true;
      wifiConnectStartedMs = millis();
    }
  }
  if (enteringQrPage) {
    networkShutdownAtMs = 0;
    wifiConnectPending = false;
    stationFallbackToSetupAp = false;
    webConfigPausedBle = true;
    if (bleReady) {
      shutdownBluetoothStack("WebConfig session");
      delay(120);
    }
    if (wifiOn && hasSelectedWifiProfile()) {
      startNetworkStack();
      if (WiFi.status() == WL_CONNECTED) {
        requestWebServerListen(true);
      } else {
        wifiConnectPending = true;
        stationFallbackToSetupAp = true;
        wifiConnectStartedMs = millis();
      }
    } else {
      startSetupAccessPoint();
    }
  }
  // Entering and leaving the QR page both begin a fresh sleep interval. The QR
  // page adds its awake grace period without modifying the saved timeout.
  if (leavingQrPage || enteringQrPage) lastWakeMs = millis();
  pendingUiRefresh = true;
}

void backToSettings(lv_event_t *e) {
  SettingsView previousView = settingsView;
  openSettingsView(SETTINGS_HOME);
  if (previousView == SETTINGS_WIFI || previousView == SETTINGS_WIFI_PASSWORD) {
    wifiConnectPending = false;
    scheduleNetworkShutdown(100UL);
  }
}

void renderSettingsBackButton() {
  // Omote pages must leave this (8,6)-(50,36) footprint clear - several of
  // them used to place their first card/button at y=4, which drew over this
  // button and hid it entirely rather than just recolouring it.
  if (menuStyle == 0) {
    // A navy pill with the accent-blue hairline, matching the Stormy cards.
    lv_obj_t *back = makeButton(content, LV_SYMBOL_LEFT, 8, 6, 42, 30, lvRgb(20, 34, 62));
    lv_obj_set_style_radius(back, 15, 0);
    lv_obj_set_style_border_width(back, 1, 0);
    lv_obj_set_style_border_color(back, lvRgb(52, 88, 150), 0);
    lv_obj_set_style_border_opa(back, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(back, backToSettings, LV_EVENT_CLICKED, nullptr);
    return;
  }
  // OMOTE layouts, drawn Stormy in style 2
  lv_obj_t *back = makeOmoteButton(content, LV_SYMBOL_LEFT, 8, 6, 42, 30, lvRgb(0x50, 0x50, 0x50));
  lv_obj_add_event_cb(back, backToSettings, LV_EVENT_CLICKED, nullptr);
}

void renderSettingsPage() {
  // Deliberately does NOT unconditionally mark this as "activity" any more
  // (that used to force physicalNavLastKeyMs/physicalNavOutlineHidden to
  // show the outline on every screen appearing, including reaching Settings
  // by a normal touch tap or swipe). The outline must only ever appear from
  // physical D-pad/OK/Back use - physicalNavLastKeyMs is already kept fresh
  // by the "if (pressed) physicalNavLastKeyMs = now;" line in serviceKeypad()
  // for every physical button press while Settings is showing, including the
  // Stop+Forward combo that enters it, so no separate reset is needed here.
  // physicalNavFocusChanged() below reads that same recency to decide
  // whether the initial auto-focus on this screen's first row should be
  // visible or start hidden.
  //
  // Every settings screen is rebuilt from scratch on each visit (fresh LVGL
  // objects), so the D-pad/OK focus group from the previous screen would
  // otherwise be left holding pointers to deleted widgets. makeSettingRow()/
  // makeOmoteRow() repopulate it as the new screen's rows are created.
  //
  // A rebuild happens for two very different reasons: a genuine navigation
  // to a different screen (Home -> Debug, Back, etc.) - which should land
  // on the first row at the top, as before - and a same-screen rebuild
  // triggered by something on THIS screen changing (a switch toggling, a
  // slider moving), which should not
  // be visible to the user as navigation at all. Only the latter restores
  // the previously focused row and scroll position, decided by comparing
  // settingsView against what was last rendered.
  bool sameScreenRebuild = physicalNavGroup && settingsView == physicalNavLastRenderedView;
  physicalNavPendingRefocusIndex = -1;
  physicalNavPendingScrollValid = false;
  if (sameScreenRebuild) {
    lv_obj_t *focused = lv_group_get_focused(physicalNavGroup);
    if (focused) {
      for (uint8_t i = 0; i < physicalNavRegisteredCount; i++) {
        if (physicalNavRegisteredObjs[i] == focused) {
          physicalNavPendingRefocusIndex = (int16_t)i;
          break;
        }
      }
    }
    if (content) {
      physicalNavPendingScrollY = lv_obj_get_scroll_y(content);
      physicalNavPendingScrollValid = true;
    }
  }
  physicalNavLastRenderedView = settingsView;
  physicalNavRegisteredCount = 0;
  if (physicalNavGroup) lv_group_remove_all_objs(physicalNavGroup);
  physicalNavStopBreathing();
  switch (settingsView) {
    case SETTINGS_WIFI: renderWifiPage(); break;
    case SETTINGS_WIFI_PASSWORD: renderWifiPasswordPage(); break;
    case SETTINGS_WIFI_QR: renderWifiQrPage(); break;
    case SETTINGS_BLUETOOTH: renderBluetoothPage(); break;
    case SETTINGS_CLOCK: renderClockPage(); break;
    case SETTINGS_CLOCK_CITY: renderClockCityPage(); break;
    case SETTINGS_DISPLAY: renderDisplayPage(); break;
    case SETTINGS_BUTTONS: renderButtonsPage(); break;
    case SETTINGS_DEBUG: renderDebugPage(); break;
    case SETTINGS_BATTERY: renderBatteryPage(); break;
    case SETTINGS_BACKUP: renderBackupRestorePage(); break;
    case SETTINGS_ABOUT: renderAboutPage(); break;
    default: renderSettingsHome(); break;
  }
  // Every settings page, including the OMOTE layouts Stormy reuses.
  if (menuStyle == 0) applyStormyBackground();
  if (physicalNavPendingRefocusIndex >= 0 &&
      physicalNavPendingRefocusIndex < physicalNavRegisteredCount) {
    lv_group_focus_obj(physicalNavRegisteredObjs[physicalNavPendingRefocusIndex]);
  }
  if (physicalNavPendingScrollValid && content) {
    lv_obj_scroll_to_y(content, physicalNavPendingScrollY, LV_ANIM_OFF);
  }
}
