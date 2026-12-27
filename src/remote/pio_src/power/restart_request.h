#pragma once

#include <Arduino.h>

extern volatile bool restartPending;
extern volatile bool hardRestartPending;

void serviceRestartRequests(unsigned long now);
