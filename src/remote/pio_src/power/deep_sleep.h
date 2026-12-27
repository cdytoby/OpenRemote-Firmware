#pragma once

#include <Arduino.h>
#include <esp_sleep.h>

uint8_t normaliseDeepSleepMinutes(int minutes);
uint8_t deepSleepSliderIndex(uint8_t minutes);
uint8_t deepSleepMinutesForIndex(int index);
bool waitForWakeInputsIdle(bool accelerometerWake, bool keypadWake,
                           uint16_t timeoutMs = 320);
void releaseDeepSleepPinHolds();
void restoreDeepSleepRuntimeState(esp_sleep_wakeup_cause_t wakeCause);
bool enterDeepPowerSleep(bool allowQrPage = false);
