#pragma once

#include <Arduino.h>

extern bool chargingState;
extern unsigned long chargingAnimationStartMs;

bool updateChargingState();
void initialiseChargingState();
