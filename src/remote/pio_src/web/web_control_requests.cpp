#include "web/web_control_requests.h"

#include <Arduino.h>
#include <WiFi.h>

#include "clock/wall_clock.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

portMUX_TYPE webControlMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool webWifiScanRequested = false;
WebWifiRequest webWifiRequest;
WebClockRequest webClockRequest;
char webWifiStatusText[96] = "Ready";
unsigned long webWifiActionNotBeforeMs = 0;

void serviceWebControlRequests(unsigned long now) {
  bool startScan = false;
  if (webWifiScanRequested && !wifiScanPending) {
    webWifiScanRequested = false;
    startScan = true;
  }

  WebClockRequest clockRequest;
  bool hasClockRequest = false;
  portENTER_CRITICAL(&webControlMux);
  if (webClockRequest.pending) {
    clockRequest = webClockRequest;
    webClockRequest.pending = false;
    hasClockRequest = true;
  }
  portEXIT_CRITICAL(&webControlMux);

  if (hasClockRequest) {
    clockEnabled = clockRequest.enabled;
    clockUseInternetTime = clockRequest.useInternetTime;
    clock24Hour = clockRequest.use24Hour;
    clockUtcOffsetMinutes = clockRequest.utcOffsetMinutes;
    clockCityName = clockRequest.city;
    if (!clockUseInternetTime && clockRequest.hasManualEpoch) {
      manualClockEpoch = clockRequest.manualEpoch;
    }
    applyClockMode(!clockUseInternetTime && clockRequest.hasManualEpoch);
    saveSettings();
    if (clockUseInternetTime) requestInternetTimeSync();
    pendingUiRefresh = true;
    Serial.printf("WebConfig Clock: %s, %s, %s, %s, UTC offset %+d min\n",
                  clockEnabled ? "visible" : "hidden",
                  clockUseInternetTime ? "Internet" : "manual",
                  clock24Hour ? "24-hour" : "12-hour",
                  clockCityName.c_str(), (int)clockUtcOffsetMinutes);
  }

  if (startScan) {
    wifiOn = true;
    saveSettings();
    networkShutdownAtMs = 0;
    WiFi.scanDelete();
    wifiScanKeepSetupAp = setupApActive;
    WiFi.persistent(false);
    setWifiSleepForBluetooth();
    WiFi.setAutoReconnect(true);
    if (setupApActive) {
      WiFi.mode(WIFI_AP_STA);
    } else {
      startNetworkStack();
      WiFi.mode(WIFI_STA);
      networkStackActive = true;
    }
    wifiScanCount = -2;
    wifiScanResultCount = 0;
    wifiScanPending = true;
    wifiScanStartPending = true;
    wifiScanAttempt = 0;
    wifiScanStartAtMs = now + WIFI_SCAN_SETTLE_MS;
  }

  if ((int32_t)(now - webWifiActionNotBeforeMs) < 0) return;
  WebWifiRequest wifiRequest;
  bool hasWifiRequest = false;
  portENTER_CRITICAL(&webControlMux);
  if (webWifiRequest.action != WEB_WIFI_NONE) {
    wifiRequest = webWifiRequest;
    webWifiRequest.action = WEB_WIFI_NONE;
    hasWifiRequest = true;
  }
  portEXIT_CRITICAL(&webControlMux);
  if (!hasWifiRequest) return;

  String ssid = wifiRequest.ssid;
  if (wifiRequest.action == WEB_WIFI_FORGET) {
    bool wasConnected = WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid;
    bool wasSelected = selectedWifiSsid == ssid;
    forgetWifiCredentials(ssid);
    if (wasConnected || wasSelected) {
      WiFi.setAutoReconnect(false);
      WiFi.disconnect(false, true);
      wifiConnectPending = false;
      stationFallbackToSetupAp = false;
    }
    snprintf(webWifiStatusText, sizeof(webWifiStatusText), "Forgot %s", ssid.c_str());
    if (webConfigQrPageActive() && (wasConnected || wasSelected)) {
      startSetupAccessPoint();
    }
    pendingUiRefresh = settingsView == SETTINGS_WIFI;
    return;
  }

  String password = wifiRequest.useSavedPassword
    ? savedWifiPassword(ssid) : String(wifiRequest.password);
  if (wifiRequest.useSavedPassword && findWifiProfile(ssid) < 0) {
    snprintf(webWifiStatusText, sizeof(webWifiStatusText),
             "No saved password for %s", ssid.c_str());
    return;
  }
  wifiOn = true;
  selectedWifiSsid = ssid;
  if (!wifiRequest.useSavedPassword) saveWifiCredentials(ssid, password);
  else saveSettings();
  networkShutdownAtMs = 0;
  wifiScanPending = false;
  wifiScanStartPending = false;
  WiFi.scanDelete();
  WiFi.persistent(false);
  setWifiSleepForBluetooth();
  WiFi.setAutoReconnect(true);
  if (setupApActive) {
    WiFi.mode(WIFI_AP_STA);
  } else {
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_STA);
    networkStackActive = true;
  }
  WiFi.begin(ssid.c_str(), password.c_str());
  wifiConnectPending = true;
  wifiConnectStartedMs = now;
  snprintf(webWifiStatusText, sizeof(webWifiStatusText),
           "Connecting to %s...", ssid.c_str());
  pendingUiRefresh = settingsView == SETTINGS_WIFI;
  Serial.printf("WebConfig Wi-Fi: connecting to %s%s\n", ssid.c_str(),
                setupApActive ? " while setup AP remains active" : "");
}
