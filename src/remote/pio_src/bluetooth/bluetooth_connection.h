#pragma once

#include <Arduino.h>

// Both delays exist to keep esp_ble_gap_update_conn_params() away from the
// instant a sleep or wake transition happens, which is what could block
// Bluedroid's GAP task. The idle wait is the longer of the two because
// nothing is waiting on it; the active wait only has to clear the wake path.
static const uint32_t BLE_CONN_PROFILE_IDLE_DELAY_MS = 2500;
static const uint32_t BLE_CONN_PROFILE_ACTIVE_DELAY_MS = 250;

static const uint32_t BLE_POST_CONNECT_GRACE_MS = 60UL * 1000UL;

// Link tuning is deferred out of the GAP callbacks and held off until the
// peer has finished encrypting. See OpenRemoteBleServerCallbacks::onConnect.
static const uint32_t BLE_LINK_SETUP_DELAY_MS = 900;

// Profiles, slowest to fastest: idle (power saving), responsive (normal HID),
// voice (continuous ATVV audio).
enum BleConnectionProfile : uint8_t {
  BLE_PROFILE_IDLE = 0,
  BLE_PROFILE_RESPONSIVE,
  BLE_PROFILE_VOICE
};

extern volatile bool bleConnected;
#if defined(CONFIG_BLUEDROID_ENABLED)
extern esp_bd_addr_t blePeerAddress;
#endif
extern bool blePeerAddressValid;
extern bool bleIdleConnectionProfileRequested;
extern bool bleConnProfilePending;
extern uint8_t bleRequestedConnProfile;
extern volatile uint16_t bleConnHandle;
extern volatile bool bleConnHandleValid;
extern volatile bool bleDataLenExtended;
extern volatile bool bleLinkSetupPending;
extern volatile bool bleDataLenRequestPending;
extern unsigned long bleLinkSetupAtMs;
extern volatile uint16_t bleConnIntervalUnits;

void refreshBluetoothBondState();
void advertiseBluetoothHid();
void serviceBluetoothSearch(unsigned long now);
void requestBluetoothConnectionProfileMode(BleConnectionProfile profile);
void requestBluetoothConnectionProfile(bool idle);
void scheduleBluetoothConnectionProfile(bool idle, uint32_t delayMs);
void serviceBluetoothConnectionProfile(unsigned long now);
void serviceBluetoothLinkSetup(unsigned long now);
