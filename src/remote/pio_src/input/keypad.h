#pragma once

#include <Arduino.h>

extern bool physicalRedHeld;
extern bool physicalBlueHeld;

void serviceHardwarePowerHold(unsigned long now);
void serviceKeypad(unsigned long now);
