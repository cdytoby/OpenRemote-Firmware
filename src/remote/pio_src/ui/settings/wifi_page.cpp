#include "ui/settings/wifi_page.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/wifi_password_page.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static void chooseWifiNetwork(lv_event_t *e) {
  int index = (int)(intptr_t)lv_event_get_user_data(e);
  if (index < 0 || index >= wifiScanResultCount) return;
  // Picking a network starts a fresh entry: a draft left from a previous
  // attempt must not appear pre-filled under a different SSID.
  if (selectedWifiSsid != wifiScanResults[index].ssid) {
    wifiPasswordDraft = "";
    wifiPasswordVisible = false;
  }
  selectedWifiSsid = wifiScanResults[index].ssid;
  if (wifiScanResults[index].encryption == WIFI_AUTH_OPEN) {
    // An already-saved open network used to just silently reconnect here,
    // same as tapping it the first time - there was no LCD path to forget
    // it afterward (only the password page has a Forget button, and open
    // networks never visited it). Route to the same manage/forget page
    // secured networks already use once it's saved; a brand new open
    // network still connects immediately below for one-tap simplicity.
    if (findWifiProfile(selectedWifiSsid) >= 0) {
      openSettingsView(SETTINGS_WIFI_PASSWORD);
      return;
    }
    saveWifiCredentials(selectedWifiSsid, "");
    WiFi.disconnect(false, false);
    WiFi.setAutoReconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(selectedWifiSsid.c_str());
    networkStackActive = true;
    wifiConnectPending = true;
    wifiConnectStartedMs = millis();
    pendingUiRefresh = true;
    return;
  }
  openSettingsView(SETTINGS_WIFI_PASSWORD);
}

static void renderWifiPageOmote() {
  char status[64];
  if (WiFi.status() == WL_CONNECTED) {
    snprintf(status, sizeof(status), "%s  %s", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
  } else if (wifiConnectPending) {
    snprintf(status, sizeof(status), "Connecting to %s...", selectedWifiSsid.c_str());
  } else if (findWifiProfile(selectedWifiSsid) >= 0) {
    snprintf(status, sizeof(status), "Saved: %s", selectedWifiSsid.c_str());
  } else {
    snprintf(status, sizeof(status), "Not connected");
  }
  // y=44, not 4 - clears the back button's (8,6)-(50,36) footprint in this
  // same content object.
  lv_obj_t *statusCard = makeOmoteCard(content, 44, 36);
  makeLabel(statusCard, status, 14, 10, &lv_font_montserrat_12,
            WiFi.status() == WL_CONNECTED ? lvRgb(0x21, 0x96, 0xF3) : textPrimary());

  lv_obj_t *keepCard = makeOmoteCard(content, 88, 48);
  makeOmoteRow(keepCard, "Stay connected", "Uses more battery", 0, 48, &keepWifiConnected);

  lv_obj_t *scan = makeOmoteButton(content, wifiScanPending ? "Scanning..." : "Scan networks",
                                   8, 144, 224, 36, lvRgb(0x21, 0x96, 0xF3));
  lv_obj_add_event_cb(scan, beginWifiScan, LV_EVENT_CLICKED, nullptr);
  if (wifiScanPending) lv_obj_add_state(scan, LV_STATE_DISABLED);

  int visible = max(0, min(wifiScanCount, 10));
  if (wifiScanCount == 0) {
    makeLabel(content, "No Wi-Fi networks found", 12, 194, &lv_font_montserrat_12, textPrimary());
  }
  for (int i = 0; i < visible; i++) {
    String label = wifiScanResults[i].ssid;
    if (findWifiProfile(label) >= 0) label += "  Saved";
    else if (wifiScanResults[i].encryption != WIFI_AUTH_OPEN) label += "  " LV_SYMBOL_EYE_CLOSE;
    lv_obj_t *network = makeOmoteButton(content, label.c_str(), 8, 188 + i * 40, 224, 36);
    lv_obj_add_event_cb(network, chooseWifiNetwork, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
}

void renderWifiPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  renderTopBar("Wi-Fi", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderWifiPageOmote();
}

void connectSelectedWifi(const String &password, bool saveCredential) {
  if (!selectedWifiSsid.length()) return;
  if (saveCredential) saveWifiCredentials(selectedWifiSsid, password);
  networkShutdownAtMs = 0;
  stopSetupAccessPoint(false);
  WiFi.disconnect(false, false);
  makeInternalRamForWifi();
  setWifiSleepForBluetooth();
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.begin(selectedWifiSsid.c_str(), password.c_str());
  networkStackActive = true;
  wifiConnectPending = true;
  wifiConnectStartedMs = millis();
  openSettingsView(SETTINGS_WIFI);
}

void useSavedWifiEvent(lv_event_t *e) {
  int profile = findWifiProfile(selectedWifiSsid);
  if (profile < 0) {
    pendingUiRefresh = true;
    return;
  }
  connectSelectedWifi(wifiProfiles[profile].password, false);
}

void forgetSavedWifiEvent(lv_event_t *e) {
  String forgottenSsid = selectedWifiSsid;
  // Check before forgetWifiCredentials() removes the profile - an open
  // network is saved with an empty password (see chooseWifiNetwork()).
  bool wasOpenNetwork = savedWifiPassword(forgottenSsid).isEmpty();
  bool wasConnected = WiFi.status() == WL_CONNECTED && WiFi.SSID() == forgottenSsid;
  forgetWifiCredentials(forgottenSsid);
  if (wasConnected) {
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, true);
  }
  wifiConnectPending = false;
  stationFallbackToSetupAp = false;
  wifiPasswordArea = nullptr;
  if (wasOpenNetwork) {
    // There's nothing to type for an open network - exit to the Wi-Fi list
    // instead of falling through to the password-entry keyboard below,
    // which doesn't apply here and just adds a confusing extra step.
    selectedWifiSsid = "";
    openSettingsView(SETTINGS_WIFI);
    return;
  }
  // Keep the unsaved SSID only as the password-entry target. Automatic station
  // connection paths require a saved profile and will ignore this value.
  selectedWifiSsid = forgottenSsid;
  pendingUiRefresh = true;
}
