#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "display/openremote_display.h"

extern OpenRemoteDisplay tft;
extern Arduino_DataBus *agfxBus;
extern Arduino_GFX *agfx;
extern uint8_t activeDisplayDriver;
