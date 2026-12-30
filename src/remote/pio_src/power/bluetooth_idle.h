#pragma once

#include <Arduino.h>

static const uint32_t BLE_CONNECTED_IDLE_POLL_MS = 100;
static const uint32_t BLE_CONNECTED_IDLE_MOTION_CONFIRM_MS = 80;

extern bool tca8418Ready;
extern bool awaitingButtonWake;
extern unsigned long buttonWakeWindowEndMs;
extern bool bleConnectedIdleActive;
extern bool bleIdleAccelerometerWake;
extern unsigned long nextBleConnectedIdleMotionMs;
extern unsigned long bleIdleMotionAboveSinceMs;

void enterBleConnectedIdle();
void leaveBleConnectedIdle();
bool connectionsHeldLongEnough(unsigned long now);
void releaseIdleConnections();
void enterLowPowerWait();
