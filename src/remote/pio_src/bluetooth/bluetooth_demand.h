#pragma once

#include <Arduino.h>

extern bool bleActivitySessionReleased;
extern volatile unsigned long bleKeepAliveUntilMs;

void findActivitiesUsingBluetooth();
bool bluetoothActivitySessionRequired();
bool connectedIdleRequired();
bool bluetoothSettingsPageActive();
bool bluetoothPairingWindowOpen();
bool bluetoothRuntimeRequired();
