#pragma once

#include <Arduino.h>

extern volatile bool settingsSavePending;
extern volatile bool widgetRangesSavePending;
extern volatile bool settingsSaveBlocked;
extern unsigned long settingsSaveAtMs;

void scheduleBatteryHistorySave();
void scheduleSettingsSave();
void scheduleBluetoothPairingsSave(uint32_t delayMs);
void savePendingSettings();
void flushSettingsToCard();
void serviceSettingsSave(unsigned long now);
