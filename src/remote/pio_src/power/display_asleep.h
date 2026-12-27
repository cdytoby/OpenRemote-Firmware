#pragma once

#include <Arduino.h>

// One pass of loop() while the screen is off.
void serviceDisplayAsleep(unsigned long now);
