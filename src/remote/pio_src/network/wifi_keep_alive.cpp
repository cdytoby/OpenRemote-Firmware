#include "network/wifi_keep_alive.h"

#include <Arduino.h>
#include <WiFi.h>

#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "input/touch_input.h"
#include "model/runtime_pages.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/settings/settings_navigation.h"
#include "usb/usb_serial.h"
#include "weather/weather_service.h"
#include "web/web_transfer.h"

/*
  Settings > Wi-Fi "Stay connected".

  Nothing shuts the station down for being idle while this is on (see
  scheduleNetworkShutdown()), and this brings it back whenever it is gone: at
  boot, after a drop, after the setup access point closes, and after Bluetooth
  needed Wi-Fi's memory to start (makeInternalRamForBle()).

  A short drop is left to the driver's own auto-reconnect. If that has not
  worked in 20 s the network is probably out of reach, so the radio goes off
  between attempts, from 15 s up to 2 minutes apart, and up to 30 minutes with
  the screen off - a permanent scan would flatten the battery.
*/
static const uint32_t KEEP_WIFI_ATTEMPT_MS = 20000UL;
static const uint32_t KEEP_WIFI_RETRY_MIN_MS = 15000UL;
static const uint32_t KEEP_WIFI_RETRY_MAX_MS = 120000UL;
static const uint32_t KEEP_WIFI_RETRY_MAX_DARK_MS = 30UL * 60UL * 1000UL;
static bool keepWifiAttempting = false;
static unsigned long keepWifiAttemptStartedMs = 0;
static unsigned long keepWifiNextAttemptMs = 0;   // 0 = now
static uint32_t keepWifiRetryMs = KEEP_WIFI_RETRY_MIN_MS;

static void resetKeepWifiRetry() {
  keepWifiAttempting = false;
  keepWifiNextAttemptMs = 0;
  keepWifiRetryMs = KEEP_WIFI_RETRY_MIN_MS;
}

static void delayKeepWifiRetry(unsigned long now) {
  keepWifiAttempting = false;
  keepWifiNextAttemptMs = now + keepWifiRetryMs;
  if (!keepWifiNextAttemptMs) keepWifiNextAttemptMs = 1;
  keepWifiRetryMs = min(keepWifiRetryMs * 2, displaySleeping ? KEEP_WIFI_RETRY_MAX_DARK_MS
                                                             : KEEP_WIFI_RETRY_MAX_MS);
}

// Bluetooth is in use and would not leave Wi-Fi enough internal RAM.
static bool bluetoothLeavesNoRoom() {
  if (!bleReady || !bluetoothRuntimeRequired()) return false;
  size_t internalFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (internalFree >= WIFI_BESIDE_BLE_MIN_INTERNAL_HEAP) return false;
  Serial.printf("Wi-Fi: waiting, internal heap %u with Bluetooth on\n", (unsigned)internalFree);
  return true;
}

/*
  Connects when the remote is picked up, if what is open has commands for Home
  Assistant, MQTT or Homebridge, so that the first one does not wait for Wi-Fi.
  Off again after 15 seconds without a command.
*/
static const uint32_t WAKE_WIFI_MS = 15000UL;
static bool wakeWifiWanted = false;

void connectWifiAfterWake() {
  wakeWifiWanted = wifiOn && hasAnyWifiProfile() && !wifiKeepAliveWanted() && openPageNeedsWifi();
}

void serviceWifiAfterWake(unsigned long now) {
  if (!wakeWifiWanted) return;
  // Anything else that uses the radio connects by itself.
  if (displaySleeping || !wifiOn || networkStackActive || setupApActive || wifiScanPending ||
      wifiConnectPending || ntpSyncPending || webConfigTransferBusy() || usbSdTransferActive()) {
    wakeWifiWanted = false;
    return;
  }
  // Starting the radio takes a moment: never under a finger.
  if (bleStartDeferred || touchWasDown || lvTouchDown) return;
  wakeWifiWanted = false;
  if (bluetoothLeavesNoRoom()) return;
  ensureSelectedWifiProfile();
  startNetworkStack();
  scheduleNetworkShutdown(WAKE_WIFI_MS);
}

void serviceKeepWifiConnected(unsigned long now) {
  // Try at once when the remote is picked up, however long the last wait was.
  static bool wasDark = false;
  if (wasDark && !displaySleeping) resetKeepWifiRetry();
  wasDark = displaySleeping;
  if (!wifiKeepAliveWanted()) {
    resetKeepWifiRetry();
    return;
  }
  bool wifiUiActive = pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
    (settingsView == SETTINGS_WIFI || settingsView == SETTINGS_WIFI_PASSWORD ||
     settingsView == SETTINGS_WIFI_QR);

  if (WiFi.status() == WL_CONNECTED) {
    resetKeepWifiRetry();
    return;
  }

  // Something else is using the radio, or is already connecting it.
  if (wifiUiActive || setupApActive || wifiScanPending || wifiConnectPending ||
      ntpSyncPending || weatherOwnsRadio || bleStartDeferred ||
      webConfigTransferBusy() || usbSdTransferActive()) {
    keepWifiAttempting = false;
    return;
  }

  if (networkStackActive) {
    if (!keepWifiAttempting) {
      keepWifiAttempting = true;
      keepWifiAttemptStartedMs = now;
    } else if ((uint32_t)(now - keepWifiAttemptStartedMs) >= KEEP_WIFI_ATTEMPT_MS) {
      Serial.printf("Wi-Fi: stay connected - '%s' not reachable, next try in %lu s\n",
                    selectedWifiSsid.c_str(), (unsigned long)(keepWifiRetryMs / 1000UL));
      stopNetworkStack();
      delayKeepWifiRetry(now);
    }
    return;
  }

  if (keepWifiNextAttemptMs && (int32_t)(now - keepWifiNextAttemptMs) < 0) return;
  // Starting the radio blocks for about 300 ms: never under a finger.
  if (touchWasDown || lvTouchDown) return;
  if (bluetoothLeavesNoRoom()) {
    delayKeepWifiRetry(now);
    return;
  }
  ensureSelectedWifiProfile();
  Serial.printf("Wi-Fi: stay connected - connecting to %s\n", selectedWifiSsid.c_str());
  startNetworkStack();
  if (!networkStackActive) {
    delayKeepWifiRetry(now);
    return;
  }
  keepWifiAttempting = true;
  keepWifiAttemptStartedMs = millis();
}
