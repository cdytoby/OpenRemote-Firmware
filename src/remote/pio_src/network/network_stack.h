#pragma once

#include <Arduino.h>
#include <WiFi.h>

static const uint32_t NETWORK_IDLE_SHUTDOWN_MS = 1200UL;

// Wi-Fi takes about 40 KB of internal RAM. Starting it beside Bluetooth with
// less than this free would leave too little for either to work.
static const size_t WIFI_BESIDE_BLE_MIN_INTERNAL_HEAP = 52UL * 1024UL;

extern bool networkStackActive;
extern bool wifiConnectPending;
extern bool pendingNetworkApply;
extern bool stationFallbackToSetupAp;
extern unsigned long networkShutdownAtMs;
extern unsigned long wifiConnectStartedMs;

bool webConfigQrPageActive();
void scheduleNetworkShutdown(uint32_t delayMs = NETWORK_IDLE_SHUTDOWN_MS);
bool ensureStationConnected(uint32_t timeoutMs = 15000UL);
void serviceNetworkPower(unsigned long now);
void forgetLastIpAddress();
void applyWifiPowerSave();
void serviceWifiPowerSave(unsigned long now);
void beginStation(const String &ssid, const String &password);
void serviceStationChannel(unsigned long now);
void makeInternalRamForWifi();
bool recoverWifiRadio(wifi_mode_t targetMode, const char *reason);
void startNetworkStack();
void parkNetworkStackForBle();
void stopNetworkStack();
String formatMacAddress(const uint8_t mac[6]);
