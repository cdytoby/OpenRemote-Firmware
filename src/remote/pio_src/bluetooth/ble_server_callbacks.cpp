#include "bluetooth/ble_server_callbacks.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>

#include "audio/microphone.h"
#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "control/held_commands.h"
#include "power/battery_log.h"
#include "ui/bluetooth_pairing_overlay.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

void OpenRemoteBleServerCallbacks::onConnect(BLEServer *server) {
  bleConnected = true;
  bleLinkEventsForLog++;
  bleBonded = true;
  bleSuspended = false;
  if (blePairingMode) bleNewPairing = true;
  blePairingMode = false;
  bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
  bleBondStateSavePending = true;
  bleDeviceProvisionPending = true;
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  // Restore what this host negotiated last time rather than assuming
  // on-request. A GET_CAPS still overwrites it, so the host always wins when
  // it bothers to speak.
  atvvInteractionModel = atvvRememberedInteractionModel;
  atvvCapsRequestPending = false;
  atvvCapsSeenThisConnection = false;
  nextAtvvDebugMs = millis();
  // Only advance the overlay if the user actually started a pairing; this
  // callback also fires for every ordinary reconnect.
  if (blePairUiRequest == BLE_PAIR_UI_ADVERTISING) {
    requestBlePairingOverlay(BLE_PAIR_UI_CONNECTING, BLE_PAIR_FAIL_NONE);
  }
  Serial.printf("BLE HID/ATVV: host connected; voice model=%s (remembered)\n",
                atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK
                  ? "hold-to-talk" : "on-request");
}

#if defined(CONFIG_BLUEDROID_ENABLED)
void OpenRemoteBleServerCallbacks::onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) {
  if (!param) return;
  memcpy(blePeerAddress, param->connect.remote_bda, sizeof(blePeerAddress));
  blePeerAddressValid = true;
  requestBluetoothConnectionProfile(false);
}

void OpenRemoteBleServerCallbacks::onConnParamsUpdate(esp_bd_addr_t remoteBda, uint16_t interval,
                                                      uint16_t latency, uint16_t timeout,
                                                      esp_bt_status_t status) {
  Serial.printf("BLE HID: params interval=%.1f ms latency=%u timeout=%u ms status=%d\n",
                interval * 1.25f, latency, timeout * 10U, (int)status);
}
#endif

#if defined(CONFIG_NIMBLE_ENABLED)
// Neither of these existed before. onConnect had a Bluedroid-only overload
// and onMtuChanged was never implemented for either stack, so the firmware
// never found out what MTU a connection actually settled on.
//
// That is what killed voice after a reconnect. BLEDevice::setMTU(247) only
// sets our *preferred* MTU; the exchange itself is a procedure someone has
// to start, and the peer is not obliged to. When it did not, the link stayed
// at the 23 byte default, atvvChooseStreamFormat() read 23 at GET_CAPS time
// and locked in 20 byte frames every 5ms, and all 200 notifications a second
// failed with BLE_HS_ENOMEM. Buttons kept working because HID sends a
// handful of reports, not 200 a second.
void OpenRemoteBleServerCallbacks::onConnect(BLEServer *server, ble_gap_conn_desc *desc) {
  if (!desc) return;
  bleConnHandle = desc->conn_handle;
  bleConnHandleValid = true;
  uint16_t mtu = ble_att_mtu(desc->conn_handle);
  Serial.printf("BLE HID: connected, MTU=%u\n", (unsigned)mtu);
  // Record only. 3.52 called ble_gattc_exchange_mtu() and
  // ble_gap_set_data_len() from right here and pairing began failing
  // immediately every time:
  //   connected -> MTU exchange -> data length extension -> pairing failed
  // Both re-enter the host stack from inside its own GAP event callback,
  // while the peer is still encrypting the link. Neither is urgent, so both
  // are now deferred to loop() and held off until encryption has settled.
  bleDataLenExtended = false;
  bleLinkSetupPending = true;
  bleLinkSetupAtMs = millis() + BLE_LINK_SETUP_DELAY_MS;
}

// The third NimBLE callback that was never implemented - onConnParamsUpdate
// existed only in its Bluedroid form, so the actual connection interval has
// never once been visible on this build. It decides how much can be put on
// air per event, and therefore whether a 50 frame/second stream can drain at
// all. Requesting a fast interval and never checking the answer is how a
// stream can be refused for want of buffers while everything else looks
// correctly negotiated.
void OpenRemoteBleServerCallbacks::onConnParamsUpdate(uint16_t connHandle, uint16_t interval,
                                                      uint16_t latency, uint16_t timeout,
                                                      uint8_t status) {
  (void)connHandle;
  bleConnIntervalUnits = interval;
  Serial.printf("BLE HID: connection params now interval=%.2f ms latency=%u "
                "timeout=%u ms status=%u%s\n",
                interval * 1.25f, latency, timeout * 10U, status,
                (interval * 1.25f) > 30.0f
                  ? "  <- too slow to drain a 50 frame/s audio stream" : "");
}

void OpenRemoteBleServerCallbacks::onMtuChanged(BLEServer *server, ble_gap_conn_desc *desc,
                                                uint16_t mtu) {
  (void)desc;
  Serial.printf("BLE HID: MTU negotiated to %u\n", (unsigned)mtu);
  // Re-request DLE once the real MTU is known - a big MTU without it is
  // exactly the combination that starves the mbuf pool - but again from
  // loop(), not from inside this callback.
  bleDataLenRequestPending = true;
  // Re-pick the framing now the real MTU is known. Skipped mid-stream: the
  // host is decoding against the frame size we advertised in CAPS_RESP, so
  // changing it under an active stream would corrupt it.
  // Only re-pick the framing if the host has not yet been told one. Once
  // CAPS_RESP has gone out, that frame size is what the host decodes
  // against, and changing it here is what broke reconnects.
  if (!atvvAudioStarted && atvvCapsRequestPending) atvvChooseStreamFormat();
  else if (!atvvAudioStarted) {
    Serial.println("BLE HID: MTU rose after capabilities were sent - keeping "
                   "the advertised format for this session");
  }
}
#endif

void OpenRemoteBleServerCallbacks::onDisconnect(BLEServer *server) {
  bleConnected = false;
  bleLinkEventsForLog++;
  if (realMicrophoneActive) microphoneStopPending = true;
  heldBleHidCommand = nullptr;
  heldVoiceSearchCommand = nullptr;
  heldVoiceSearchFromTouch = false;
  heldVoiceSearchPhysicalKey = 0;
  resetAtvvVoiceSession(true);
  atvvInteractionModel = ATVV_INTERACTION_ON_REQUEST;
  blePeerAddressValid = false;
  bleIdleConnectionProfileRequested = false;
  bleRequestedConnProfile = 0xFF;
  // Drop any queued profile change with the link. Otherwise an idle request
  // queued moments before a drop could land on the next connection - which
  // may well be the user picking the remote back up.
  bleConnProfilePending = false;
  bleConnHandleValid = false;
  bleLinkSetupPending = false;
  bleDataLenRequestPending = false;
  atvvCapsHoldUntilMs = 0;
  atvvRxSubscribed = false;
  atvvCtlSubscribed = false;
  // Per-connection, so they must not survive the link that created them.
  atvvRxPeerSubscribed = false;
  atvvCtlPeerSubscribed = false;
  // Losing the link while the overlay still says CONNECTING means bonding
  // never completed - report it rather than silently returning to the menu.
  if (blePairUiRequest == BLE_PAIR_UI_CONNECTING) {
    requestBlePairingOverlay(BLE_PAIR_UI_FAILED, BLE_PAIR_FAIL_LINK_LOST);
  }
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  if (!bleShutdownInProgress && !bleSuspended &&
      (blePairingMode || bluetoothRuntimeRequired())) advertiseBluetoothHid();
  Serial.println("BLE HID/ATVV: host disconnected");
}

OpenRemoteBleServerCallbacks bleServerCallbacks;
