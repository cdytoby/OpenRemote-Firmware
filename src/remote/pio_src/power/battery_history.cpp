#include "power/battery_history.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_records.h"
#include "power/battery_gauge.h"
#include "power/battery_statistics.h"
#include "power/charging_state.h"
#include "settings/config_file.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"

static uint32_t batteryHistorySavedEpoch = 0;

static const uint32_t BATTERY_HISTORY_MAGIC = 0x4F524248UL;
BatteryHistoryStore batteryHistory = {};
unsigned long nextBatteryHistoryCheckMs = 0;

void loadBatteryHistory() {
  memset(&batteryHistory, 0, sizeof(batteryHistory));
  preferences.begin(PREFERENCES_NAMESPACE, true);
  size_t length = preferences.getBytesLength("batHist");
  if (length == sizeof(batteryHistory)) {
    preferences.getBytes("batHist", &batteryHistory, sizeof(batteryHistory));
  }
  batteryPowerModeKnown = preferences.getBool("batModeKnown", false);
  batteryPowerModeCharging = preferences.getBool("batModePlug", false);
  batteryPowerModeChangedEpoch = preferences.getULong("batModeAt", 0);
  batteryPowerModeStartPercent = preferences.getFloat("batModePct", -1.0f);
  batterySinceFullKnown = preferences.getBool("fullChgOk", false);
  batterySinceFullEpoch = preferences.getULong("fullChgAt", 0);
  batterySinceFullStartPercent = preferences.getFloat("fullChgPct", -1.0f);
  batteryDischargePercentTotal = preferences.getFloat("dsgPct", 0.0f);
  batteryDischargeHoursTotal = preferences.getFloat("dsgHours", 0.0f);
  batteryDischargeSegmentActive = preferences.getBool("dsgOpen", false);
  batteryDischargeSegmentEpoch = preferences.getULong("dsgAt", 0);
  batteryDischargeSegmentStartPercent = preferences.getFloat("dsgStart", -1.0f);
  // Reset once per fix that invalidated what was learned: 5.85 (charger
  // time) and 5.88 (placeholder-clock segments). One key, renamed per fix.
  bool chargerTimeFixed = preferences.getBool("dsg588", false);
  preferences.end();
  if (!chargerTimeFixed) {
    // Before 5.85 the model learned charger time after a completed charge
    // (the TP4056 topping up on the cable), so its average is too slow. Start
    // again once; the open segment cannot be trusted either.
    batteryDischargePercentTotal = 0.0f;
    batteryDischargeHoursTotal = 0.0f;
    batteryDischargeSegmentActive = false;
    batteryDischargeSegmentEpoch = 0;
    batteryDischargeSegmentStartPercent = -1.0f;
    saveBatteryDischargeModel();
    preferences.begin(PREFERENCES_NAMESPACE, false);
    preferences.putBool("dsg588", true);
    preferences.end();
    Serial.println("Battery model: learned average reset once for 5.88");
  }
  if (!isfinite(batteryDischargePercentTotal) || batteryDischargePercentTotal < 0.0f ||
      !isfinite(batteryDischargeHoursTotal) || batteryDischargeHoursTotal < 0.0f) {
    batteryDischargePercentTotal = 0.0f;
    batteryDischargeHoursTotal = 0.0f;
  }
  if (!isfinite(batteryDischargeSegmentStartPercent) ||
      batteryDischargeSegmentStartPercent < 0.0f ||
      batteryDischargeSegmentStartPercent > 100.0f) {
    batteryDischargeSegmentActive = false;
    batteryDischargeSegmentEpoch = 0;
    batteryDischargeSegmentStartPercent = -1.0f;
  }
  if (batteryHistory.magic != BATTERY_HISTORY_MAGIC ||
      batteryHistory.count > 49 || batteryHistory.next >= 49) {
    memset(&batteryHistory, 0, sizeof(batteryHistory));
    batteryHistory.magic = BATTERY_HISTORY_MAGIC;
  }
}

static void saveBatteryHistory() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putBytes("batHist", &batteryHistory, sizeof(batteryHistory));
  preferences.end();
}

void serviceBatteryHistory(unsigned long now, bool force) {
  if (!force && (int32_t)(now - nextBatteryHistoryCheckMs) < 0) return;
  nextBatteryHistoryCheckMs = now + 60000UL;
  time_t epoch = (time_t)batteryClockEpoch();
  float percent = readBatteryPercent();
  if (!epoch || percent < 0.0f) return;
  if (!batteryPowerModeKnown || !batteryPowerModeChangedEpoch) {
    resetBatteryMeasurementWindow(chargingState);
  }

  BatteryHistorySample newest = {};
  for (uint8_t i = 0; i < batteryHistory.count && i < 49; i++) {
    if (batteryHistory.samples[i].epoch > newest.epoch) newest = batteryHistory.samples[i];
  }
  const uint32_t minimumInterval = force ? 15UL * 60UL : BATTERY_SAMPLE_INTERVAL_SEC;
  if (newest.epoch && (uint32_t)epoch - newest.epoch < minimumInterval) return;

  batteryHistory.magic = BATTERY_HISTORY_MAGIC;
  batteryHistory.samples[batteryHistory.next] = {(uint32_t)epoch, percent};
  batteryHistory.next = (batteryHistory.next + 1) % 49;
  if (batteryHistory.count < 49) batteryHistory.count++;
  saveBatteryHistory();
  if ((uint32_t)epoch - batteryHistorySavedEpoch >= 24UL * 60UL * 60UL) {
    scheduleBatteryHistorySave();
  }
  Serial.printf("Battery history: %.1f%% at %lu\n", percent, (unsigned long)epoch);
}

/*
  Battery history.

  Measured values, not settings, so it is the other way round here: flash is
  where they are written, at any time and also while the microphone has the
  card's pins, and the card has a copy for when flash has been erased.

  Per remote, as the pairings are: it belongs to one battery. Only the samples
  and the learned average are copied. The time since the last full charge and
  the discharge being measured end when a charger is connected, and flash
  cannot be erased without one.
*/
static bool batteryHistoryEmpty() {
  return batteryHistory.count == 0 && batteryDischargePercentTotal == 0.0f &&
         batteryDischargeHoursTotal == 0.0f;
}

void loadBatteryHistoryFromCard() {
  if (!sdReady || !batteryHistoryEmpty()) return;
  JsonDocument doc(&psramJsonAllocator);
  loadConfigFile(BATTERY_HISTORY_PATH, doc);
  JsonObjectConst saved = doc["remotes"][remoteBoardId()].as<JsonObjectConst>();
  if (saved.isNull()) return;
  for (JsonVariantConst sample : saved["samples"].as<JsonArrayConst>()) {
    uint32_t epoch = sample[0] | 0UL;
    float percent = sample[1] | -1.0f;
    if (!epoch || percent < 0.0f || percent > 100.0f) continue;
    if (batteryHistory.count >= 49) break;
    batteryHistory.samples[batteryHistory.count++] = {epoch, percent};
  }
  batteryHistory.next = batteryHistory.count % 49;
  float percentTotal = saved["dischargePercent"] | 0.0f;
  float hoursTotal = saved["dischargeHours"] | 0.0f;
  if (percentTotal > 0.0f && hoursTotal > 0.0f) {
    batteryDischargePercentTotal = percentTotal;
    batteryDischargeHoursTotal = hoursTotal;
  }
  saveBatteryHistory();
  saveBatteryDischargeModel();
  Serial.printf("Battery history: %u samples read from the SD card\n",
                (unsigned)batteryHistory.count);
}

bool saveBatteryHistoryToCard() {
  if (settingsSaveBlocked || batteryHistoryEmpty()) return true;
  if (!sdReady) return false;
  JsonDocument doc(&psramJsonAllocator);
  loadConfigFile(BATTERY_HISTORY_PATH, doc);
  JsonObject entry = doc["remotes"][remoteBoardId()].to<JsonObject>();
  entry["dischargePercent"] = batteryDischargePercentTotal;
  entry["dischargeHours"] = batteryDischargeHoursTotal;
  JsonArray samples = entry["samples"].to<JsonArray>();
  uint8_t oldest = batteryHistory.count < 49 ? 0 : batteryHistory.next;
  for (uint8_t i = 0; i < batteryHistory.count; i++) {
    const BatteryHistorySample &from = batteryHistory.samples[(oldest + i) % 49];
    JsonArray sample = samples.add<JsonArray>();
    sample.add(from.epoch);
    sample.add(roundf(from.percent * 100.0f) / 100.0f);
  }
  if (!saveConfigFile(BATTERY_HISTORY_PATH, doc)) return false;
  batteryHistorySavedEpoch = batteryClockEpoch();
  return true;
}
