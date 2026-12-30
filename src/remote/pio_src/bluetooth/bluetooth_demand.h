#pragma once

#include <Arduino.h>

extern bool idleConnectionsReleased;
extern volatile unsigned long bleKeepAliveUntilMs;

void findActivityConnections();
bool openPageNeedsWifi();
bool bluetoothActivitySessionRequired();
bool connectedIdleRequired();
bool bluetoothSettingsPageActive();
bool bluetoothPairingWindowOpen();
bool bluetoothRuntimeRequired();
