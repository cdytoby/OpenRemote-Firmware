#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "display/openremote_display.h"

extern OpenRemoteDisplay tft;
extern Arduino_DataBus *agfxBus;
extern Arduino_GFX *agfx;
extern uint8_t activeDisplayDriver;

bool startArduinoDisplay();
void drawArduinoBitmap(int32_t x, int32_t y, const uint16_t *pixels, int32_t w, int32_t h);
