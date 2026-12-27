#pragma once

#include <Arduino.h>
#include <BLEDevice.h>

class OpenRemoteAtvvTxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override;
};

extern OpenRemoteAtvvTxCallbacks atvvTxCallbacks;
