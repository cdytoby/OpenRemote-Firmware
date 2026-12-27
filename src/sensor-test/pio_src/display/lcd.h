#pragma once

#include <Arduino_GFX_Library.h>

static const int LCD_WIDTH = 240;
static const int LCD_HEIGHT = 320;

extern Arduino_GFX *gfx;

void lcdPowerOn();
void startLcd();
