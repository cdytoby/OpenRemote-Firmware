#include "network/wifi_profiles.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_demand.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"

String selectedWifiSsid;

WifiProfile wifiProfiles[MAX_WIFI_PROFILES];
uint8_t wifiProfileCount = 0;

String wifiProfileKey(char field, uint8_t index) {
  char key[9];
  snprintf(key, sizeof(key), "wifi%c%u", field, index);
  return String(key);
}

int findWifiProfile(const String &ssid) {
  for (uint8_t i = 0; i < wifiProfileCount; i++) {
    if (wifiProfiles[i].ssid == ssid) return i;
  }
  return -1;
}

bool hasSelectedWifiProfile() {
  return selectedWifiSsid.length() && findWifiProfile(selectedWifiSsid) >= 0;
}

// hasSelectedWifiProfile() only answers "is the CURRENTLY selected SSID a
// saved one" - a user can have a network saved without it being the active
// selection (e.g. right after forgetting/re-picking, or a profile added via
// WebConfig). Internet Time only needs SOME saved network to exist; it
// doesn't care which. ensureSelectedWifiProfile() then makes that network
// the active selection so startNetworkStack() (which only calls WiFi.begin()
// when hasSelectedWifiProfile() is true) actually has something to connect to.
bool hasAnyWifiProfile() {
  return wifiProfileCount > 0;
}

// "Stay connected" is on and there is a network to stay connected to. Not once
// the screen has been off long enough for deep sleep.
bool wifiKeepAliveWanted() {
  return !idleConnectionsReleased && keepWifiConnected && wifiOn && hasAnyWifiProfile();
}

void ensureSelectedWifiProfile() {
  if (hasSelectedWifiProfile() || !wifiProfileCount) return;
  selectedWifiSsid = wifiProfiles[0].ssid;
}

void saveWifiProfiles() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putUChar("wifiCnt", wifiProfileCount);
  for (uint8_t i = 0; i < MAX_WIFI_PROFILES; i++) {
    String ssidKey = wifiProfileKey('S', i);
    String passKey = wifiProfileKey('P', i);
    if (i < wifiProfileCount) {
      preferences.putString(ssidKey.c_str(), wifiProfiles[i].ssid);
      preferences.putString(passKey.c_str(), wifiProfiles[i].password);
    } else {
      preferences.remove(ssidKey.c_str());
      preferences.remove(passKey.c_str());
    }
  }
  int selected = findWifiProfile(selectedWifiSsid);
  preferences.putString("ssid", selected >= 0 ? selectedWifiSsid : "");
  preferences.putString("pass", selected >= 0 ? wifiProfiles[selected].password : "");
  preferences.end();
  scheduleSettingsSave();
}

void saveWifiCredentials(const String &ssid, const String &password) {
  if (!ssid.length()) return;
  int index = findWifiProfile(ssid);
  if (index < 0) {
    if (wifiProfileCount < MAX_WIFI_PROFILES) {
      index = wifiProfileCount++;
    } else {
      for (uint8_t i = 1; i < MAX_WIFI_PROFILES; i++) {
        wifiProfiles[i - 1] = wifiProfiles[i];
      }
      index = MAX_WIFI_PROFILES - 1;
    }
  }
  wifiProfiles[index].ssid = ssid;
  wifiProfiles[index].password = password;
  selectedWifiSsid = ssid;
  saveWifiProfiles();
}

void forgetWifiCredentials(const String &ssid) {
  int index = findWifiProfile(ssid);
  if (index < 0) return;
  bool wasSelected = selectedWifiSsid == ssid;
  for (uint8_t i = index + 1; i < wifiProfileCount; i++) {
    wifiProfiles[i - 1] = wifiProfiles[i];
  }
  if (wifiProfileCount) wifiProfileCount--;
  wifiProfiles[wifiProfileCount].ssid = "";
  wifiProfiles[wifiProfileCount].password = "";
  if (wasSelected) selectedWifiSsid = "";
  saveWifiProfiles();
}

String savedWifiPassword(const String &ssid) {
  int index = findWifiProfile(ssid);
  return index >= 0 ? wifiProfiles[index].password : String();
}
