#pragma once

#include <Arduino.h>
#include <esp_pm.h>

extern bool powerManagementReady;
extern esp_pm_lock_handle_t awakeNoLightSleepLock;

bool configureApplicationPowerMode(bool connectedIdle);
