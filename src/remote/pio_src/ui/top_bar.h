#pragma once

#include <Arduino.h>

extern int8_t topBarTitleSlideDirection;

void layoutTopBarTitle();
void renderTopBar(const char *title, bool allowDevices);
void applyTopBarForBoundPage();
