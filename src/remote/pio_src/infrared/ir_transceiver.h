#pragma once

#include <Arduino.h>

#include "model/device.h"

void startInfrared();
void stopIrReceiver();
bool transmitLocalIrCommand(const DeviceCommand &command);
void serviceIrLearning(unsigned long now);
void handleIrLearnStart();
void handleIrLearnStatus();
void handleIrLearnCancel();
