#pragma once

#include <Arduino.h>
#include <array>

using DisplayConfiguration = std::array<uint32_t, 5>;

DisplayConfiguration currentDisplayConfiguration();
void startDisplayPanel();
void logDisplayConfiguration();
void restartIfDisplayChanged(const DisplayConfiguration &startedDisplay);
