#pragma once

#include <Arduino.h>

extern int activeActivity;
extern int activeDevice;
extern int activeDeviceButton;
extern int8_t pendingDeviceOpen;
extern int8_t pendingActivityOpen;
extern bool pendingLeaveActivity;

void enterActivity(uint8_t index);
void openDevice(uint8_t index);
