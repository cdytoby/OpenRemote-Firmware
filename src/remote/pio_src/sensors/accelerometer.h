#pragma once

#include <Arduino.h>

extern bool lis3dhReady;

bool configureLis3dhAwake();
uint8_t motionWakeAngleDegrees();
bool configureLis3dhBleIdleOrientation();
bool configureLis3dhMotionWake();
bool configureLis3dhDeepSleepWake();
void initLIS3DH();
bool readLIS3DH(int16_t &x, int16_t &y, int16_t &z);
float movementAngleDegrees();
