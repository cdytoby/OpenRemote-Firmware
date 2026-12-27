#pragma once

#include <Arduino.h>

extern volatile bool remoteIdentifyRequested;

void serviceRemoteIdentify(unsigned long now);
