#include "settings/settings_scheduler.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_records.h"
#include "power/battery_history.h"
#include "settings/settings_store.h"

volatile bool settingsSavePending = false;
volatile bool widgetRangesSavePending = false;
static volatile bool pairingsSavePending = false;
static bool batteryHistorySavePending = false;
volatile bool settingsSaveBlocked = false;   // factory reset: nothing may be written back
unsigned long settingsSaveAtMs = 0;
static unsigned long pairingsSaveAtMs = 0;
static unsigned long batteryHistorySaveAtMs = 0;

void scheduleBatteryHistorySave() {
  batteryHistorySaveAtMs = millis() + 2000UL;
  batteryHistorySavePending = true;
}

static void savePendingBatteryHistory() {
  if (!batteryHistorySavePending) return;
  batteryHistorySavePending = !saveBatteryHistoryToCard();
  if (batteryHistorySavePending) batteryHistorySaveAtMs = millis() + 3000UL;
}

void scheduleSettingsSave() {
  settingsSaveAtMs = millis() + 600UL;
  settingsSavePending = true;
}

void scheduleBluetoothPairingsSave(uint32_t delayMs) {
  pairingsSaveAtMs = millis() + delayMs;
  pairingsSavePending = true;
}

// The flags go down before saving, so that a change made meanwhile is not lost.
void savePendingSettings() {
  bool settingsDue = settingsSavePending, rangesDue = widgetRangesSavePending;
  settingsSavePending = false;
  widgetRangesSavePending = false;
  bool settingsFailed = settingsDue && !saveSettingsToCard();
  bool rangesFailed = rangesDue && !saveWidgetRanges();
  if (!settingsFailed && !rangesFailed) return;
  settingsSaveAtMs = millis() + 3000UL;
  if (settingsFailed) settingsSavePending = true;
  if (rangesFailed) widgetRangesSavePending = true;
}

static void savePendingPairings() {
  if (!pairingsSavePending) return;
  pairingsSavePending = false;
  if (!saveBluetoothPairingsToCard()) scheduleBluetoothPairingsSave(3000);
}

// Writes what is waiting, now. Called before every sleep and restart.
void flushSettingsToCard() {
  savePendingSettings();
  savePendingPairings();
  savePendingBatteryHistory();
}

void serviceSettingsSave(unsigned long now) {
  if ((settingsSavePending || widgetRangesSavePending) &&
      (int32_t)(now - settingsSaveAtMs) >= 0) savePendingSettings();
  // Later than the settings: NimBLE needs a moment to store all its records.
  if (pairingsSavePending && (int32_t)(now - pairingsSaveAtMs) >= 0) savePendingPairings();
  if (batteryHistorySavePending && (int32_t)(now - batteryHistorySaveAtMs) >= 0) {
    savePendingBatteryHistory();
  }
}
