#include "network/wifi_connect.h"

#include <Arduino.h>
#include <WiFi.h>

#include "clock/wall_clock.h"
#include "model/runtime_pages.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "settings/user_settings.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "web/web_control_requests.h"
#include "web/web_server.h"

void serviceWifiSettingsReconnect(unsigned long now) {
  bool stationUiNeedsReconnect =
    pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
    (settingsView == SETTINGS_WIFI || settingsView == SETTINGS_WIFI_QR) &&
    !setupApActive && !wifiScanPending && !wifiConnectPending && wifiOn &&
    selectedWifiSsid.length() && findWifiProfile(selectedWifiSsid) >= 0 &&
    WiFi.status() != WL_CONNECTED;
  if (stationUiNeedsReconnect) {
    networkShutdownAtMs = 0;
    if (!networkStackActive) startNetworkStack();
    else {
      String password = savedWifiPassword(selectedWifiSsid);
      setWifiSleepForBluetooth();
      WiFi.setAutoReconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.begin(selectedWifiSsid.c_str(), password.c_str());
    }
    wifiConnectPending = true;
    wifiConnectStartedMs = now;
    stationFallbackToSetupAp = settingsView == SETTINGS_WIFI_QR;
    pendingUiRefresh = true;
  }
}

void serviceWifiConnect(unsigned long now) {
  if (wifiConnectPending) {
    if (WiFi.status() == WL_CONNECTED || (uint32_t)(now - wifiConnectStartedMs) > 15000UL) {
      bool connected = WiFi.status() == WL_CONNECTED;
      wifiConnectPending = false;
      selectedWifiSsid = connected ? WiFi.SSID() : selectedWifiSsid;
      snprintf(webWifiStatusText, sizeof(webWifiStatusText),
               connected ? "Connected to %s" : "Could not connect to %s",
               selectedWifiSsid.c_str());
      if (webConfigQrPageActive()) {
        if (!connected && stationFallbackToSetupAp) {
          stationFallbackToSetupAp = false;
          startSetupAccessPoint();
        } else if (connected) {
          stationFallbackToSetupAp = false;
          requestWebServerListen(true);
        }
      } else if (connected && clockUseInternetTime) {
        requestInternetTimeSync();
      } else {
        scheduleNetworkShutdown();
      }
      pendingUiRefresh = settingsView == SETTINGS_WIFI ||
                         settingsView == SETTINGS_WIFI_QR;
    }
  }
}
