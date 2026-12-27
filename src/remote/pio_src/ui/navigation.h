#pragma once

#include <Arduino.h>

extern int activeActivity;
extern int activeDevice;
extern int activeDeviceButton;
extern int8_t pendingDeviceOpen;
extern int8_t pendingActivityOpen;

void activateActivity(uint8_t index);
void openDevice(uint8_t index);
