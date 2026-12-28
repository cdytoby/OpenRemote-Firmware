#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>

extern BLEService *atvvService;
extern BLECharacteristic *atvvTx;
extern BLECharacteristic *atvvRx;
extern BLECharacteristic *atvvCtl;
extern BLE2902 *atvvRxCccd;
extern BLE2902 *atvvCtlCccd;
extern bool atvvRxSubscribed;
extern bool atvvCtlSubscribed;
extern unsigned long nextAtvvDebugMs;
extern volatile bool atvvRxPeerSubscribed;
extern volatile bool atvvCtlPeerSubscribed;

void serviceAtvvVoice(unsigned long now);
bool setupAtvvService(BLEServer *server);
void serviceAtvvDebug(unsigned long now);
