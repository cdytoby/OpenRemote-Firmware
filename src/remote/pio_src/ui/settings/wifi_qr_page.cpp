#include "ui/settings/wifi_qr_page.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "display/lcd_panel.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "ui/basic_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"
#include "web/web_request.h"
#include "web/web_server.h"

lv_obj_t *setupApStatusLabel = nullptr;
unsigned long nextSetupApStatusRefreshMs = 0;

void refreshSetupApStatusLabel() {
  if (!setupApStatusLabel) return;
  char apStatus[80];
  if (wifiConnectPending && !setupApActive) {
    snprintf(apStatus, sizeof(apStatus), "Connecting to %s...", selectedWifiSsid.c_str());
  } else if (!setupApActive && WiFi.status() == WL_CONNECTED) {
    snprintf(apStatus, sizeof(apStatus), "%s\n%s", WiFi.SSID().c_str(),
             WiFi.localIP().toString().c_str());
  } else {
    snprintf(apStatus, sizeof(apStatus), "IP %s  Clients %u",
             WiFi.softAPIP().toString().c_str(), WiFi.softAPgetStationNum());
  }
  lv_label_set_text(setupApStatusLabel, apStatus);
}

static void renderWifiQrPageOmote() {
  bool stationConnected = !setupApActive && WiFi.status() == WL_CONNECTED;
  bool connectionReady = stationConnected || setupApActive;
  if (!connectionReady) {
    makeLabel(content, "Connecting to saved Wi-Fi...", 18, 112, &lv_font_montserrat_12, textPrimary());
    lv_obj_t *sub = makeLabel(content, "Setup AP starts automatically if needed", 15, 140,
                              &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(sub, LV_OPA_60, 0);
    setupApStatusLabel = makeLabel(content, "", 18, 172, &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(setupApStatusLabel, LV_OPA_60, 0);
    refreshSetupApStatusLabel();
    nextSetupApStatusRefreshMs = millis() + 1000UL;
    return;
  }
  if (webServerStartFailed) {
    // The address would only lead to a refused connection.
    lv_obj_t *failed = makeLabel(content, "WebConfig could not start", 18, 112,
                                 &lv_font_montserrat_12, textPrimary());
    lv_obj_set_width(failed, LCD_W - 36);
    lv_obj_t *advice = makeLabel(content, "Not enough memory. Restart the remote and try again.",
                                 18, 140, &lv_font_montserrat_10, textPrimary());
    lv_obj_set_width(advice, LCD_W - 36);
    lv_label_set_long_mode(advice, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_opa(advice, LV_OPA_60, 0);
    return;
  }
  String payload = stationConnected
    ? webConfigUrl()
    : String("WIFI:T:nopass;S:") + setupApSsid + ";;";
  // No card/background here - a QR code needs to sit on a clean quiet
  // background to scan reliably, and this project's own black is already
  // higher-contrast than a grey box would be.
  // y=40, not 22 - clears the back button's (8,6)-(50,36) footprint (the
  // QR's left edge otherwise sat right under it).
  lv_obj_t *qr = lv_qrcode_create(content, 166, lv_color_black(), lv_color_white());
  lv_obj_set_pos(qr, (LCD_W - 166) / 2, 40);
  lv_qrcode_update(qr, payload.c_str(), payload.length());

  lv_obj_t *scanLabel = makeLabel(content, stationConnected ? "Scan to open WebConfig" : "Open network - no password",
            0, 214, &lv_font_montserrat_12, textPrimary());
  lv_obj_set_width(scanLabel, LCD_W);
  lv_obj_set_style_text_align(scanLabel, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *wifiLabel = makeLabel(content, stationConnected ? "Connected Wi-Fi" :
            (setupApActive ? setupApSsid.c_str() : "Turn Wi-Fi on to start setup"), 0, 236,
            &lv_font_montserrat_10, textPrimary());
  lv_obj_set_width(wifiLabel, LCD_W);
  lv_obj_set_style_text_align(wifiLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(wifiLabel, LV_OPA_60, 0);

  setupApStatusLabel = makeLabel(content, "", 0, 252, &lv_font_montserrat_10, textPrimary());
  lv_obj_set_width(setupApStatusLabel, LCD_W);
  lv_obj_set_style_text_align(setupApStatusLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_opa(setupApStatusLabel, LV_OPA_60, 0);
  refreshSetupApStatusLabel();
  nextSetupApStatusRefreshMs = millis() + 1000UL;
}

void renderWifiQrPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  renderTopBar("WebConfig", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderWifiQrPageOmote();
}
