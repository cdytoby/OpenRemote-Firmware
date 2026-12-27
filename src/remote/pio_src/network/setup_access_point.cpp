#include "network/setup_access_point.h"

#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>

#include "bluetooth/bluetooth_stack.h"
#include "network/network_stack.h"
#include "network/wifi_scan.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "web/web_server.h"

static const uint16_t DNS_PORT = 53;

DNSServer dnsServer;
bool dnsServerStarted = false;
bool setupApActive = false;

bool setupApPausedBle = false;
String setupApSsid;
String setupToken;

void ensureSetupIdentity() {
  if (setupApSsid.length() && setupToken.length()) return;
  uint64_t chipId = ESP.getEfuseMac();
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%04X", (uint16_t)(chipId & 0xFFFF));
  setupApSsid = String("OpenRemote-") + suffix;
  setupToken = String((uint32_t)(chipId >> 16), HEX) + String((uint32_t)chipId, HEX);
}

void startSetupAccessPoint() {
  Serial.println("startSetupAccessPoint: called");
  if (setupApActive) {
    Serial.println("startSetupAccessPoint: already active, skipping");
    return;
  }
  ensureSetupIdentity();
  if (!requestWebServerStopAndWait()) {
    Serial.println("startSetupAccessPoint: web server stop timed out, aborting");
    return;
  }

  if (wifiScanPending) {
    WiFi.scanDelete();
    wifiScanPending = false;
    wifiScanStartPending = false;
  }
  if (bleReady) {
    setupApPausedBle = true;
    stopBluetoothRadio("setup AP");
    delay(120);
  }

  // Keep this as close as possible to the stock Arduino ESP32 open-AP example.
  // Phones must associate first; DNS/WebServer captive routing happens after.
  bool apStarted = false;
  for (uint8_t attempt = 1; attempt <= 3 && !apStarted; attempt++) {
    if (!recoverWifiRadio(WIFI_AP, "setup AP")) continue;
    apStarted = WiFi.softAP(setupApSsid.c_str());
    if (!apStarted) {
      WiFi.mode(WIFI_OFF);
      delay(220);
    }
  }
  if (!apStarted) {
    Serial.println("Setup AP: failed to start");
    if (setupApPausedBle && bluetoothOn) {
      setupApPausedBle = false;
      applyBluetoothState();
    }
    return;
  }
  delay(250);
  dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
  dnsServerStarted = true;
  setupApActive = true;
  // The core 0 worker owns the listener and rebinds it after the interface
  // transition, without blocking the LCD/touch loop on core 1.
  requestWebServerListen(true);
  lastWakeMs = millis();
  Serial.printf("Setup AP: %s / open / %s\n", setupApSsid.c_str(),
                WiFi.softAPIP().toString().c_str());
}

void stopSetupAccessPoint(bool resumeStation) {
  bool setupWasActive = dnsServerStarted || setupApActive || setupApPausedBle;
  if (dnsServerStarted) {
    dnsServer.stop();
    dnsServerStarted = false;
  }
  if (setupApActive) {
    WiFi.softAPdisconnect(true);
    setupApActive = false;
    networkStackActive = false;
    Serial.println("Setup AP: off");
  }
  if (setupApPausedBle) {
    setupApPausedBle = false;
    if (bluetoothOn) applyBluetoothState();
  }
  if (resumeStation && wifiOn) startNetworkStack();
  if (setupWasActive) lastWakeMs = millis();
}
