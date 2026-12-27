#pragma once

#include <Arduino.h>

static const uint8_t MAX_WIFI_PROFILES = 8;

struct WifiProfile {
  String ssid;
  String password;
};

extern String selectedWifiSsid;
extern WifiProfile wifiProfiles[MAX_WIFI_PROFILES];
extern uint8_t wifiProfileCount;

String wifiProfileKey(char field, uint8_t index);
int findWifiProfile(const String &ssid);
bool hasSelectedWifiProfile();
bool hasAnyWifiProfile();
bool wifiKeepAliveWanted();
void ensureSelectedWifiProfile();
void saveWifiProfiles();
void saveWifiCredentials(const String &ssid, const String &password);
void forgetWifiCredentials(const String &ssid);
String savedWifiPassword(const String &ssid);
