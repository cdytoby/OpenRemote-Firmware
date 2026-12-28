#include "network/wifi_scan.h"

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "settings/user_settings.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "web/web_control_requests.h"

static const uint16_t WIFI_SCAN_RETRY_DELAY_MS = 450;
static const uint8_t WIFI_SCAN_MAX_ATTEMPTS = 2;

bool wifiScanPending = false;
bool wifiScanStartPending = false;
bool wifiScanKeepSetupAp = false;
int wifiScanCount = -2;
uint8_t wifiScanAttempt = 0;
unsigned long wifiScanStartAtMs = 0;

WifiScanEntry wifiScanResults[MAX_WIFI_SCAN_RESULTS];
uint8_t wifiScanResultCount = 0;

void beginWifiScan(lv_event_t *e) {
  if (!wifiOn) return;
  stopSetupAccessPoint(false);
  WiFi.scanDelete();
  networkShutdownAtMs = 0;
  startNetworkStack();
  setWifiSleepForBluetooth();
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  networkStackActive = true;
  wifiScanCount = -2;
  wifiScanKeepSetupAp = false;
  wifiScanResultCount = 0;
  wifiScanPending = true;
  wifiScanStartPending = true;
  wifiScanAttempt = 0;
  wifiScanStartAtMs = millis() + WIFI_SCAN_SETTLE_MS;
  pendingUiRefresh = true;
}

static void finishWifiScan(int result) {
  wifiScanResultCount = 0;
  for (int i = 0; i < result && wifiScanResultCount < MAX_WIFI_SCAN_RESULTS; i++) {
    String ssid = WiFi.SSID(i);
    ssid.trim();
    if (!ssid.length()) continue;
    bool duplicate = false;
    for (uint8_t j = 0; j < wifiScanResultCount; j++) {
      if (wifiScanResults[j].ssid == ssid) {
        duplicate = true;
        if (WiFi.RSSI(i) > wifiScanResults[j].rssi) {
          wifiScanResults[j].rssi = WiFi.RSSI(i);
          wifiScanResults[j].encryption = WiFi.encryptionType(i);
        }
        break;
      }
    }
    if (duplicate) continue;
    WifiScanEntry &entry = wifiScanResults[wifiScanResultCount++];
    entry.ssid = ssid;
    entry.rssi = WiFi.RSSI(i);
    entry.encryption = WiFi.encryptionType(i);
  }
  WiFi.scanDelete();
  wifiScanCount = wifiScanResultCount;
  wifiScanPending = false;
  wifiScanStartPending = false;
  snprintf(webWifiStatusText, sizeof(webWifiStatusText),
           "%u network%s found", (unsigned)wifiScanResultCount,
           wifiScanResultCount == 1 ? "" : "s");
  wifiScanKeepSetupAp = false;
  pendingUiRefresh = settingsView == SETTINGS_WIFI;
  Serial.printf("Wi-Fi scan: %d network(s) found\n", wifiScanCount);
}

static void retryOrFinishWifiScan(unsigned long now) {
  WiFi.scanDelete();
  if (wifiScanAttempt < WIFI_SCAN_MAX_ATTEMPTS) {
    wifiScanStartPending = true;
    wifiScanStartAtMs = now + WIFI_SCAN_RETRY_DELAY_MS;
    Serial.println("Wi-Fi scan: retrying");
  } else {
    finishWifiScan(0);
  }
}

void serviceWifiScan(unsigned long now) {
  if (!wifiScanPending) return;

  if (wifiScanStartPending) {
    if ((int32_t)(now - wifiScanStartAtMs) < 0) return;
    wifiScanStartPending = false;
    wifiScanAttempt++;
    WiFi.mode(wifiScanKeepSetupAp ? WIFI_AP_STA : WIFI_STA);
    delay(80);
    // Synchronous scanning is intentional here. The UI already shows its
    // scanning state, and this avoids the ESP32-S3 async scan race that was
    // returning WIFI_SCAN_FAILED before any channel results were available.
    int result = WiFi.scanNetworks(false, false, false, 300);
    if (result >= 0) {
      finishWifiScan(result);
    } else {
      retryOrFinishWifiScan(now);
    }
    return;
  }
}
