#pragma once

#include "selftest/screen_failures.h"

void testLcdLevels(ScreenFailures &failures);
void testLcdShorts(ScreenFailures &failures);
void restoreLcdBus();
