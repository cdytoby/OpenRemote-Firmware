#pragma once

#include <Arduino.h>
#include <lvgl.h>
#include <WiFi.h>

static const uint16_t WIFI_SCAN_SETTLE_MS = 300;
static const uint8_t MAX_WIFI_SCAN_RESULTS = 12;

struct WifiScanEntry {
  String ssid;
  int32_t rssi = -127;
  wifi_auth_mode_t encryption = WIFI_AUTH_OPEN;
};

extern bool wifiScanPending;
extern bool wifiScanStartPending;
extern bool wifiScanKeepSetupAp;
extern int wifiScanCount;
extern uint8_t wifiScanAttempt;
extern unsigned long wifiScanStartAtMs;
extern WifiScanEntry wifiScanResults[MAX_WIFI_SCAN_RESULTS];
extern uint8_t wifiScanResultCount;

void beginWifiScan(lv_event_t *e);
void serviceWifiScan(unsigned long now);
