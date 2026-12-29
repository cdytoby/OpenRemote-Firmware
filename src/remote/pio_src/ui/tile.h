#pragma once

#include <Arduino.h>

#include "model/device.h"
#include "model/macro.h"
#include "model/tile.h"
#include "ui/page_ui.h"

extern UiCommandBinding *uiCommandBindings;
extern uint8_t uiCommandBindingCount;

void makeTile(uint8_t slot, const char *label, const char *iconPath, bool showText,
              uint8_t boxMode, bool repeat, DeviceCommand *command, Macro *macro,
              uint8_t deviceButton = NO_DEVICE_BUTTON, bool leavesActivity = false);
