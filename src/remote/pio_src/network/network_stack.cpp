#include "network/network_stack.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <esp_wifi.h>
#include <nvs.h>

#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "integrations/network_commands.h"
#include "model/runtime_pages.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "power/bluetooth_idle.h"
#include "settings/user_settings.h"
#include "ui/settings/settings_navigation.h"
#include "weather/weather_service.h"
#include "web/chunk_upload.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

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
  if (weatherOwnsRadio || networkCommandsNeedRadio()) return;
  networkShutdownAtMs = millis() + delayMs;
}

// Waits, so only the web server uses it.
bool ensureStationConnected(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  if (!wifiOn || !hasSelectedWifiProfile()) return false;
  startNetworkStack();
  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED &&
         (uint32_t)(millis() - started) < timeoutMs) {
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
      !weatherOwnsRadio && !networkCommandsNeedRadio()) {
    if (bluetoothActivitySessionRequired()) parkNetworkStackForBle();
    else stopNetworkStack();
  }
}

/*
  In power saving the radio naps between the router's beacons, which costs about
  a third as much. Only WebConfig and transfers need full speed, and not beside
  Bluetooth: the two share one radio, and without the naps Wi-Fi never lets go
  of it. With the screen off nobody waits for an answer, so it naps longer.
*/
static wifi_ps_type_t wantedWifiPowerSave() {
  if (!bleReady && (webServerStarted || webConfigQrPageActive() || setupApActive ||
                    webConfigTransferBusy())) return WIFI_PS_NONE;
  return bleConnectedIdleActive ? WIFI_PS_MAX_MODEM : WIFI_PS_MIN_MODEM;
}

void applyWifiPowerSave() {
  WiFi.setSleep(wantedWifiPowerSave());
}

void serviceWifiPowerSave(unsigned long now) {
  static unsigned long nextCheckMs = 0;
  if ((int32_t)(now - nextCheckMs) < 0 || chunkUploadRadioBoosted) return;
  nextCheckMs = now + 1000UL;
  if (!(WiFi.getMode() & WIFI_MODE_STA)) return;
  wifi_ps_type_t mode = WIFI_PS_NONE;
  if (esp_wifi_get_ps(&mode) == ESP_OK && mode != wantedWifiPowerSave()) applyWifiPowerSave();
}

/*
  The channel the network was last found on, so that connecting does not begin
  with a scan of all of them. Survives deep sleep. It is only where the scan
  starts, not a fixed access point, so the remote can still use another one.
*/
struct LastStation {
  char ssid[33];
  uint8_t channel;
};
static RTC_DATA_ATTR LastStation lastStation = {};
static const uint32_t STATION_CHANNEL_TRY_MS = 4000UL;
static bool stationChannelTried = false;
static unsigned long stationBeginMs = 0;

void beginStation(const String &ssid, const String &password) {
  uint8_t channel = ssid == lastStation.ssid ? lastStation.channel : 0;
  stationChannelTried = channel != 0;
  stationBeginMs = millis();
  WiFi.begin(ssid.c_str(), password.c_str(), channel);
}

// Remembers the channel, and connects without it if it did not help.
void serviceStationChannel(unsigned long now) {
  static bool wasConnected = false;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    stationChannelTried = false;
    strlcpy(lastStation.ssid, WiFi.SSID().c_str(), sizeof(lastStation.ssid));
    lastStation.channel = (uint8_t)WiFi.channel();
    Serial.printf("Wi-Fi: connected on channel %u after %lu ms\n",
                  (unsigned)lastStation.channel, now - stationBeginMs);
  }
  wasConnected = connected;
  if (connected || !stationChannelTried ||
      (int32_t)(now - stationBeginMs) < (int32_t)STATION_CHANNEL_TRY_MS) return;
  stationChannelTried = false;
  if (!networkStackActive || !(WiFi.getMode() & WIFI_MODE_STA) || wifiScanPending) return;
  Serial.printf("Wi-Fi: not found from channel %u, trying all\n", (unsigned)lastStation.channel);
  lastStation.channel = 0;
  // The driver still has the network and its password, which may be a new one
  // that is not saved yet.
  wifi_config_t config;
  if (esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK) return;
  config.sta.channel = 0;
  esp_wifi_disconnect();
  esp_wifi_set_config(WIFI_IF_STA, &config);
  esp_wifi_connect();
}

// The address the network library remembers (CONFIG_LWIP_DHCP_RESTORE_LAST_IP).
// It only asks the router for it again, but after a real restart the router
// should choose; deep sleep is what it is remembered for.
void forgetLastIpAddress() {
  nvs_handle_t storage;
  if (nvs_open("dhcp_state", NVS_READWRITE, &storage) != ESP_OK) return;
  if (nvs_erase_all(storage) == ESP_OK) nvs_commit(storage);
  nvs_close(storage);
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
  // Already off, there is nothing to end or to wait for.
  if (WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(false, false);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(180);
  }
  networkStackActive = false;
  makeInternalRamForWifi();

  for (uint8_t attempt = 1; attempt <= 3; attempt++) {
    if (WiFi.mode(targetMode)) {
      if (targetMode != WIFI_STA || attempt > 1) delay(120);
      if (WiFi.getMode() == targetMode) {
        applyWifiPowerSave();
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
  applyWifiPowerSave();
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
    beginStation(selectedWifiSsid, password);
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
