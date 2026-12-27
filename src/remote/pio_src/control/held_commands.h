#pragma once

#include <Arduino.h>

#include "model/device.h"

static const uint16_t IR_REPEAT_DELAY_MS = 420;
static const uint16_t IR_REPEAT_INTERVAL_MS = 115;

extern const DeviceCommand *heldBleHidCommand;

bool bluetoothReadyToSend();
void beginHeldIrCommand(DeviceCommand *command, bool repeat, bool fromTouch = false);
void endHeldIrCommand(DeviceCommand *command = nullptr);
void serviceHeldIrRepeat(unsigned long now);
