#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>

extern bool bleReady;
extern bool bleShutdownInProgress;
extern volatile bool bleSuspended;
extern bool webConfigPausedBle;
extern BLEServer *bleServer;
extern volatile bool bleDeviceProvisionPending;
extern volatile bool bleNewPairing;
extern bool bleStartDeferred;

void stopBluetoothRadio(const char *reason);
void shutdownBluetoothStack(const char *reason);
void serviceDeferredBleStart();
void applyBluetoothState();
void serviceBluetooth(unsigned long now);
