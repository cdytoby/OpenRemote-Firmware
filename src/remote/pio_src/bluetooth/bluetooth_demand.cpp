#include "bluetooth/bluetooth_demand.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "control/activity_sequence.h"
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

// Set when a BLE activity has been idle long enough (with Bluetooth Sleep
// on) that holding its link open is no longer worth the standby cost.
// Cleared by wakeDisplay(), so any button or motion brings the link
// straight back.
bool bleActivitySessionReleased = false;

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

static bool stepsNeedBluetooth(const ActivityStep *steps, uint8_t stepCount) {
  for (uint8_t i = 0; i < stepCount; i++) {
    if (steps[i].kind == ActivityStep::COMMAND &&
        runtimeDeviceNeedsBluetooth(steps[i].deviceIndex)) return true;
  }
  return false;
}

static bool bindingsNeedBluetooth(const PhysicalBinding *bindings) {
  for (uint8_t i = 0; i < PHYSICAL_BUTTON_COUNT; i++) {
    if (runtimeDeviceNeedsBluetooth(bindings[i].deviceIndex)) return true;
    uint8_t macro = bindings[i].macroIndex;
    if (macro < MACRO_COUNT &&
        stepsNeedBluetooth(macros[macro].steps, macros[macro].stepCount)) return true;
  }
  return false;
}

// Everything on an activity that can send a Bluetooth command. deviceMask alone
// misses macros, and the devices that a device button's own buttons control;
// the link was then dropped while the activity was open. Runs once the devices,
// macros, activities and device pages are all loaded.
void findActivitiesUsingBluetooth() {
  for (uint8_t index = 0; index < ACTIVITY_COUNT; index++) {
    Activity &activity = activities[index];
    bool needed = bindingsNeedBluetooth(activity.physicalBindings) ||
                  stepsNeedBluetooth(activity.steps, activity.stepCount) ||
                  stepsNeedBluetooth(activity.leaveSteps, activity.leaveStepCount);
    for (uint8_t i = 0; i < DEVICE_COUNT && !needed; i++) {
      needed = (activity.deviceMask & (1UL << i)) && runtimeDeviceNeedsBluetooth(i);
    }
    for (uint8_t i = 0; i < activityTileCounts[index] && !needed; i++) {
      const Tile &tile = activityTiles[index][i];
      if (tile.kind == Tile::DEVICE && tile.deviceIndex < DEVICE_COUNT) {
        needed = bindingsNeedBluetooth(devices[tile.deviceIndex].physicalBindings);
      } else if (tile.kind == Tile::MACRO) {
        int8_t macro = findRuntimeMacroIndex(tile.targetMacroId);
        needed = macro >= 0 && stepsNeedBluetooth(macros[macro].steps, macros[macro].stepCount);
      }
    }
    activity.needsBluetooth = needed;
  }
}

bool bluetoothActivitySessionRequired() {
  // A released session is treated as "no BLE activity" so every existing
  // sleep guard that consults this - light sleep, deep sleep, BLE connected
  // idle - stops being vetoed at once, rather than each having to learn
  // about the release separately. Only reachable with Bluetooth Sleep on.
  if (bleActivitySessionReleased) return false;
  if (activeDevice >= 0 && runtimeDeviceNeedsBluetooth((uint8_t)activeDevice)) {
    return true;
  }
  if (activitySequenceActive && nextQueuedStep < queuedLeaveEnd &&
      stepsNeedBluetooth(queuedSteps + nextQueuedStep, queuedLeaveEnd - nextQueuedStep)) return true;
  return activeActivity >= 0 && activeActivity < ACTIVITY_COUNT &&
         activities[activeActivity].needsBluetooth;
}

// A radio link has to survive the screen being off, so the remote idles with
// automatic light sleep (enterBleConnectedIdle()) rather than entering light
// or deep sleep, which both power the radios down.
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
