#pragma once

#include <Arduino.h>

// Reads a pin back after forcing a known level onto it. settleMicros gives the
// pad and any attached panel input time to actually reach that level - reading
// immediately after pinMode() can return the previous state on a line with
// cable capacitance behind it.
int probe(int gpio, uint8_t mode, uint32_t settleMicros = 600);
int driveAndRead(int gpio, int level, uint32_t settleMicros = 600);
