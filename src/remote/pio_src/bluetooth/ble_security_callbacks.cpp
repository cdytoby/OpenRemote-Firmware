#include "bluetooth/ble_security_callbacks.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "ui/bluetooth_pairing_overlay.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

bool OpenRemoteBleSecurityCallbacks::onSecurityRequest() { return true; }

uint32_t OpenRemoteBleSecurityCallbacks::onPassKeyRequest() { return 0; }

void OpenRemoteBleSecurityCallbacks::onPassKeyNotify(uint32_t passKey) {}

bool OpenRemoteBleSecurityCallbacks::onConfirmPIN(uint32_t passKey) { return true; }

#if defined(CONFIG_BLUEDROID_ENABLED)
void OpenRemoteBleSecurityCallbacks::onAuthenticationComplete(esp_ble_auth_cmpl_t result) {
  bleBonded = result.success;
  if (result.success) {
    blePairingMode = false;
    bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
    bleDeviceProvisionPending = true;
  }
  bleBondStateSavePending = true;
  if (blePairUiRequest == BLE_PAIR_UI_ADVERTISING ||
      blePairUiRequest == BLE_PAIR_UI_CONNECTING) {
    requestBlePairingOverlay(result.success ? BLE_PAIR_UI_SUCCESS : BLE_PAIR_UI_FAILED,
                             result.success ? BLE_PAIR_FAIL_NONE : BLE_PAIR_FAIL_AUTH);
  }
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  Serial.printf("BLE HID: pairing %s\n", result.success ? "complete" : "failed");
}
#elif defined(CONFIG_NIMBLE_ENABLED)
void OpenRemoteBleSecurityCallbacks::onAuthenticationComplete(ble_gap_conn_desc *result) {
  bleBonded = result && result->sec_state.encrypted;
  if (bleBonded) {
    blePairingMode = false;
    bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
    bleDeviceProvisionPending = true;
    // Encryption is done, so the stack is safe to drive now - no need to sit
    // out the rest of the conservative post-connect delay. Bringing this
    // forward is what gets the MTU up before the host asks for capabilities.
    if (bleLinkSetupPending) bleLinkSetupAtMs = millis() + 150;
  }
  bleBondStateSavePending = true;
  if (blePairUiRequest == BLE_PAIR_UI_ADVERTISING ||
      blePairUiRequest == BLE_PAIR_UI_CONNECTING) {
    requestBlePairingOverlay(bleBonded ? BLE_PAIR_UI_SUCCESS : BLE_PAIR_UI_FAILED,
                             bleBonded ? BLE_PAIR_FAIL_NONE : BLE_PAIR_FAIL_AUTH);
  }
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  Serial.printf("BLE HID: pairing %s\n", bleBonded ? "complete" : "failed");
}
#endif

OpenRemoteBleSecurityCallbacks bleSecurityCallbacks;
