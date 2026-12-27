#pragma once

#include <Arduino.h>
#include <BLEDevice.h>

// Whether the TV takes key presses. It subscribes to them after pairing; a TV
// that is connected but has not done so ignores every button.
class OpenRemoteKeyCallbacks : public BLECharacteristicCallbacks {
#if defined(CONFIG_NIMBLE_ENABLED)
  void onSubscribe(BLECharacteristic *characteristic, ble_gap_conn_desc *desc,
                   uint16_t subValue) override;
#endif
  void onStatus(BLECharacteristic *characteristic, Status status,
                uint32_t code) override;
};

extern OpenRemoteKeyCallbacks bleKeyCallbacks;
