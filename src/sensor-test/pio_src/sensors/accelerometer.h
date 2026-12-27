#pragma once

#include <Arduino.h>

void initLIS3DH();
bool readLIS3DH(int16_t &x, int16_t &y, int16_t &z);
