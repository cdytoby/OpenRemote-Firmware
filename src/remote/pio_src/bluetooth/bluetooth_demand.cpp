#include "bluetooth/bluetooth_demand.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "control/activity_sequence.h"
#include "integrations/network_commands.h"
#include "input/physical_buttons.h"
#include "model/activity.h"
#include "model/activity_lookup.h"
#include "model/device.h"
#include "model/physical_binding.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "model/tile.h"
#include "network/wifi_profiles.h"
#include "ui/navigation.h"
#include "ui/settings/settings_navigation.h"

// Set once the screen has been off so long that keeping Bluetooth and Wi-Fi
// connected is no longer worth the battery; see connectionsHeldLongEnough().
// Cleared by wakeDisplay(), which brings both back.
bool idleConnectionsReleased = false;

volatile unsigned long bleKeepAliveUntilMs = 0;

static bool runtimeDeviceNeedsBluetooth(uint8_t index) {
  if (index >= DEVICE_COUNT) return false;
  String transport = devices[index].transport;
  transport.toLowerCase();
  if (transport.indexOf("bluetooth") >= 0 || transport.indexOf("ble") >= 0) return true;
  for (uint8_t i = 0; i < devices[index].commandCount; i++) {
    if (devices[index].commands[i].kind == DeviceCommand::BLE_HID) return true;
  }
  return false;
}

static bool runtimeDeviceNeedsWifi(uint8_t index) {
  if (index >= DEVICE_COUNT) return false;
  for (uint8_t i = 0; i < devices[index].commandCount; i++) {
    if (isNetworkCommand(devices[index].commands[i])) return true;
  }
  return false;
}

using DeviceTest = bool (*)(uint8_t deviceIndex);

static bool stepsUse(const ActivityStep *steps, uint8_t stepCount, DeviceTest device) {
  for (uint8_t i = 0; i < stepCount; i++) {
    if (steps[i].kind == ActivityStep::COMMAND && device(steps[i].deviceIndex)) return true;
  }
  return false;
}

static bool bindingsUse(const PhysicalBinding *bindings, DeviceTest device) {
  for (uint8_t i = 0; i < PHYSICAL_BUTTON_COUNT; i++) {
    if (device(bindings[i].deviceIndex)) return true;
    uint8_t macro = bindings[i].macroIndex;
    if (macro < MACRO_COUNT &&
        stepsUse(macros[macro].steps, macros[macro].stepCount, device)) return true;
  }
  return false;
}

// Everything on an activity that can send a command. deviceMask alone misses
// macros, and the devices that a device button's own buttons control; the
// link was then dropped while the activity was open.
static bool activityUses(uint8_t index, DeviceTest device) {
  const Activity &activity = activities[index];
  if (bindingsUse(activity.physicalBindings, device) ||
      stepsUse(activity.steps, activity.stepCount, device) ||
      stepsUse(activity.leaveSteps, activity.leaveStepCount, device)) return true;
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if ((activity.deviceMask & (1UL << i)) && device(i)) return true;
  }
  for (uint8_t i = 0; i < activityTileCounts[index]; i++) {
    const Tile &tile = activityTiles[index][i];
    if (tile.kind == Tile::DEVICE && tile.deviceIndex < DEVICE_COUNT) {
      if (bindingsUse(devices[tile.deviceIndex].physicalBindings, device)) return true;
    } else if (tile.kind == Tile::MACRO) {
      int8_t macro = findRuntimeMacroIndex(tile.targetMacroId);
      if (macro >= 0 && stepsUse(macros[macro].steps, macros[macro].stepCount, device)) return true;
    }
  }
  return false;
}

// Runs once the devices, macros, activities and device pages are all loaded.
void findActivityConnections() {
  for (uint8_t index = 0; index < ACTIVITY_COUNT; index++) {
    activities[index].needsBluetooth = activityUses(index, runtimeDeviceNeedsBluetooth);
    activities[index].needsWifi = activityUses(index, runtimeDeviceNeedsWifi);
  }
}

// What is open now has commands for Home Assistant, MQTT or Homebridge.
bool openPageNeedsWifi() {
  if (activeDevice >= 0 && runtimeDeviceNeedsWifi((uint8_t)activeDevice)) return true;
  return activeActivity >= 0 && activeActivity < ACTIVITY_COUNT &&
         activities[activeActivity].needsWifi;
}

bool bluetoothActivitySessionRequired() {
  // A released session is treated as "no BLE activity" so every existing
  // sleep guard that consults this - light sleep, deep sleep, BLE connected
  // idle - stops being vetoed at once, rather than each having to learn
  // about the release separately.
  if (idleConnectionsReleased) return false;
  if (activeDevice >= 0 && runtimeDeviceNeedsBluetooth((uint8_t)activeDevice)) {
    return true;
  }
  if (activitySequenceActive && nextQueuedStep < queuedLeaveEnd &&
      stepsUse(queuedSteps + nextQueuedStep, queuedLeaveEnd - nextQueuedStep,
               runtimeDeviceNeedsBluetooth)) return true;
  return activeActivity >= 0 && activeActivity < ACTIVITY_COUNT &&
         activities[activeActivity].needsBluetooth;
}

// A radio link has to survive the screen being off for a while, so the remote
// idles with automatic light sleep (enterBleConnectedIdle()) rather than
// entering light or deep sleep, which both power the radios down. Ends with
// releaseIdleConnections().
bool connectedIdleRequired() {
  return bluetoothActivitySessionRequired() || wifiKeepAliveWanted();
}

// True while the remote is actively advertising for a new pairing.
//
// bluetoothActivitySessionRequired() covers a *established* BLE activity and
// nothing else, so both sleep paths used to treat an open pairing window as
// idle time. Light sleep then called stopBluetoothRadio(), advertising stopped
// mid-pairing, and the TV lost the advertiser it was trying to bond with -
// which on serial looked like "advertising for pairing / suspended (light
// sleep) / movement wake / advertising for pairing" over and over. Bounded by
// blePairingUntilMs (3 minutes), so this can only hold sleep off briefly, and
// bleConnected ends it as soon as the link is up.
// The Bluetooth settings page holds off sleep entirely, at the user's request.
bool bluetoothSettingsPageActive() {
  return pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
         settingsView == SETTINGS_BLUETOOTH;
}

bool bluetoothPairingWindowOpen() {
  return blePairingMode && !bleConnected &&
         (int32_t)(millis() - blePairingUntilMs) < 0;
}

bool bluetoothRuntimeRequired() {
  if (blePairingMode) return true;
  if (bleConnected && (int32_t)(bleKeepAliveUntilMs - millis()) > 0) return true;
  // The page says "waiting to reconnect", so the remote has to be findable.
  if (bluetoothSettingsPageActive()) return true;
  return bluetoothActivitySessionRequired();
}
