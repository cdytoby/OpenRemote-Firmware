#pragma once

#include <Arduino.h>

void serviceKeepWifiConnected(unsigned long now);
void connectWifiAfterWake();
void serviceWifiAfterWake(unsigned long now);
