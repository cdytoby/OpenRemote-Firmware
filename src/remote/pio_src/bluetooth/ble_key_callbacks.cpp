#include "bluetooth/ble_key_callbacks.h"

#include <Arduino.h>
#include <BLEDevice.h>

#include "bluetooth/bluetooth_hid.h"

#if defined(CONFIG_NIMBLE_ENABLED)
void OpenRemoteKeyCallbacks::onSubscribe(BLECharacteristic *characteristic, ble_gap_conn_desc *desc,
                                         uint16_t subValue) {
  (void)characteristic;
  (void)desc;
  Serial.printf("BLE HID: the TV %s key presses\n",
                (subValue & 0x0001) ? "accepts" : "no longer accepts");
}
#endif

void OpenRemoteKeyCallbacks::onStatus(BLECharacteristic *characteristic, Status status,
                                      uint32_t code) {
  (void)characteristic;
  if (status == SUCCESS_NOTIFY || status == SUCCESS_INDICATE) {
    bleKeySent = true;
    return;
  }
  Serial.printf("BLE HID: key not sent - %s (status=%d code=%u)\n",
                status == ERROR_NO_SUBSCRIBER ? "the TV has not subscribed to the keys"
                                              : "Bluetooth refused it",
                (int)status, (unsigned)code);
}

OpenRemoteKeyCallbacks bleKeyCallbacks;
