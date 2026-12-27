#pragma once

#include <Arduino.h>

bool tcaReadRegister(uint8_t reg, uint8_t &value);
void clearTca8418Interrupts();
void initTca8418();
