#pragma once

#include <Arduino.h>

extern uint8_t remotePageRowCount;

void notePopulatedRemoteRow(uint8_t row);
int themeGridStartY();
void finaliseRemotePageScrolling();
