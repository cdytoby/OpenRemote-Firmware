#include "network/network_stack.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>

#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "input/keypad.h"
#include "integrations/home_assistant.h"
#include "model/runtime_pages.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "settings/user_settings.h"
#include "ui/settings/settings_navigation.h"
#include "weather/weather_service.h"
#include "web/web_server.h"

bool networkStackActive = false;

bool wifiConnectPending = false;
bool pendingNetworkApply = false;
bool stationFallbackToSetupAp = false;
unsigned long networkShutdownAtMs = 0;
unsigned long wifiConnectStartedMs = 0;

bool webConfigQrPageActive() {
  return pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
         settingsView == SETTINGS_WIFI_QR;
}

void scheduleNetworkShutdown(uint32_t delayMs) {
  // The setup access point is still closed; the station returns after it.
  if (wifiKeepAliveWanted() && !setupApActive) return;
  bool wifiUiActive = pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
    (settingsView == SETTINGS_WIFI || settingsView == SETTINGS_WIFI_PASSWORD ||
     settingsView == SETTINGS_WIFI_QR);
  if (wifiUiActive || ntpSyncPending || wifiScanPending || wifiConnectPending) return;
  if (weatherOwnsRadio || haDirectOwnsRadio) return;
  networkShutdownAtMs = millis() + delayMs;
}

bool ensureStationConnected(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  if (!wifiOn || !hasSelectedWifiProfile()) return false;
  startNetworkStack();
  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED &&
         (uint32_t)(millis() - started) < timeoutMs) {
    serviceKeypad(millis());
    serviceHardwarePowerHold(millis());
    delay(20);
  }
  return WiFi.status() == WL_CONNECTED;
}

void serviceNetworkPower(unsigned long now) {
  if (!networkShutdownAtMs || (int32_t)(now - networkShutdownAtMs) < 0) return;
  networkShutdownAtMs = 0;
  // The setup access point is still closed; the station returns after it.
  if (wifiKeepAliveWanted() && !setupApActive) return;
  bool wifiUiActive = pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
    (settingsView == SETTINGS_WIFI || settingsView == SETTINGS_WIFI_PASSWORD ||
     settingsView == SETTINGS_WIFI_QR);
  if (!wifiUiActive && !ntpSyncPending && !wifiScanPending && !wifiConnectPending &&
      !weatherOwnsRadio && !haDirectOwnsRadio) {
    if (bluetoothActivitySessionRequired()) parkNetworkStackForBle();
    else stopNetworkStack();
  }
}

// Wi-Fi and Bluetooth share one radio. Without modem sleep Wi-Fi never lets go
// of it, and neither can hold a connection. Alone, Wi-Fi is faster without it.
void setWifiSleepForBluetooth() {
  WiFi.setSleep(bleReady);
}

// Bluetooth that was only suspended keeps its memory, and Wi-Fi then could not
// start. Unless something is using it, it is given back;
// applyBluetoothState() starts it again.
void makeInternalRamForWifi() {
  if (!bleReady || WiFi.getMode() != WIFI_OFF) return;
  size_t internalFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (internalFree >= WIFI_BESIDE_BLE_MIN_INTERNAL_HEAP) return;
  Serial.printf("Wi-Fi: internal heap %u with Bluetooth %s\n", (unsigned)internalFree,
                bluetoothRuntimeRequired() ? "in use" : "suspended");
  if (!bluetoothRuntimeRequired()) shutdownBluetoothStack("Wi-Fi needs its memory");
}

bool recoverWifiRadio(wifi_mode_t targetMode, const char *reason) {
  if (webServerStarted && !requestWebServerStopAndWait()) {
    Serial.printf("Wi-Fi: HTTP worker blocked recovery for %s\n",
                  reason ? reason : "operation");
    return false;
  }
  if (wifiScanPending) WiFi.scanDelete();
  wifiScanPending = false;
  wifiScanStartPending = false;
  MDNS.end();
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  // Always perform a cold radio transition. Leaving STA partially alive while
  // BLE owns the shared RF hardware is what made scans/AP startup remain dead
  // until a physical ESP32 reset.
  WiFi.disconnect(false, false);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  networkStackActive = false;
  delay(180);
  makeInternalRamForWifi();

  for (uint8_t attempt = 1; attempt <= 3; attempt++) {
    if (WiFi.mode(targetMode)) {
      delay(120);
      if (WiFi.getMode() == targetMode) {
        setWifiSleepForBluetooth();
        Serial.printf("Wi-Fi: radio recovered for %s on attempt %u\n",
                      reason ? reason : "operation", (unsigned)attempt);
        return true;
      }
    }
    WiFi.mode(WIFI_OFF);
    delay(180);
  }
  Serial.printf("Wi-Fi: radio recovery failed for %s\n",
                reason ? reason : "operation");
  return false;
}

void startNetworkStack() {
  if (!wifiOn) return;
  ensureSetupIdentity();

  networkShutdownAtMs = 0;
  WiFi.persistent(false);
  setWifiSleepForBluetooth();
  WiFi.setAutoReconnect(true);

  wifi_mode_t actualMode = WiFi.getMode();
  bool stationMode = actualMode == WIFI_STA || actualMode == WIFI_AP_STA;
  if (!stationMode) networkStackActive = false;
  if (WiFi.status() == WL_CONNECTED && stationMode) {
    networkStackActive = true;
    if (MDNS.begin("openremote")) MDNS.addService("http", "tcp", 80);
    return;
  }
  if (!recoverWifiRadio(WIFI_STA, "station startup")) return;
  WiFi.setAutoReconnect(true);

  if (hasSelectedWifiProfile()) {
    String password = savedWifiPassword(selectedWifiSsid);
    WiFi.begin(selectedWifiSsid.c_str(), password.c_str());
    wifiConnectStartedMs = millis();
  }
  networkStackActive = true;
  if (MDNS.begin("openremote")) MDNS.addService("http", "tcp", 80);
  Serial.println("Wi-Fi: station mode ready");
}

void parkNetworkStackForBle() {
  stopNetworkStack();
  Serial.println("Wi-Fi: fully stopped for BLE coexistence");
}

void stopNetworkStack() {
  requestWebServerStopAndWait(800UL);
  stopSetupAccessPoint(false);
  if (wifiScanPending) WiFi.scanDelete();
  wifiScanPending = false;
  wifiScanStartPending = false;
  MDNS.end();
  if (WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_OFF);
  }
  networkStackActive = false;
  Serial.println("Wi-Fi: off");
}

String formatMacAddress(const uint8_t mac[6]) {
  char text[18];
  snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(text);
}
