#pragma once

#include <Arduino.h>

enum WebWifiAction : uint8_t {
  WEB_WIFI_NONE,
  WEB_WIFI_CONNECT,
  WEB_WIFI_FORGET
};

struct WebWifiRequest {
  WebWifiAction action = WEB_WIFI_NONE;
  bool useSavedPassword = false;
  char ssid[33] = {};
  char password[65] = {};
};

struct WebClockRequest {
  bool pending = false;
  bool enabled = true;
  bool useInternetTime = true;
  bool use24Hour = false;
  bool hasManualEpoch = false;
  uint64_t manualEpoch = 0;
  int16_t utcOffsetMinutes = 600;
  char city[64] = {};
};

extern portMUX_TYPE webControlMux;
extern volatile bool webWifiScanRequested;
extern WebWifiRequest webWifiRequest;
extern WebClockRequest webClockRequest;
extern char webWifiStatusText[96];
extern unsigned long webWifiActionNotBeforeMs;

void serviceWebControlRequests(unsigned long now);
