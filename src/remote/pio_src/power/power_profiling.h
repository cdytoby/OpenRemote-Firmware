#pragma once

#include <Arduino.h>

// A window over those counters: each reader keeps its own and gets the
// shares of the time since it last looked.
struct PmWindow {
  uint64_t sleepUs;
  uint64_t cpuMaxUs;
  uint64_t totalUs;
};

bool pmWindowShares(PmWindow &window, float &sleepShare, float &cpuMaxShare);
int pmLightSleepPercentSinceLast();
