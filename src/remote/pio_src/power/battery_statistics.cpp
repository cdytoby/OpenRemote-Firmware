#include "power/battery_statistics.h"

#include <Arduino.h>

#include "clock/wall_clock.h"
#include "power/battery_gauge.h"
#include "power/battery_history.h"
#include "power/charging_state.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"

bool batteryPowerModeKnown = false;
bool batteryPowerModeCharging = false;
uint32_t batteryPowerModeChangedEpoch = 0;
float batteryPowerModeStartPercent = -1.0f;

/*
  Time since last full charge - see updateChargingState()'s unplug transition
  and currentBatteryMetrics(). batterySinceFullKnown stays false (metric not
  shown) until the battery has been seen at 100% and unplugged at least once;
  after that, batterySinceFullEpoch/StartPercent mark that full-charge unplug.
  Any partial recharge invalidates the baseline until the next full charge.
*/
bool batterySinceFullKnown = false;
uint32_t batterySinceFullEpoch = 0;
float batterySinceFullStartPercent = -1.0f;

// Set once per charging session when the battery is observed at (near) 100%,
// and consumed by the unplug transition below.
bool batteryReachedFullThisSession = false;

/*
  Long-term discharge model. Completed unplugged segments accumulate forever
  (percentage consumed / hours discharging); the currently open segment is
  stored separately so it can continue across a reboot. Charging never enters
  either total. This deliberately has different semantics from the visible
  "Time since last full charge" counter above, which a partial charge resets.
*/
float batteryDischargePercentTotal = 0.0f;
float batteryDischargeHoursTotal = 0.0f;
bool batteryDischargeSegmentActive = false;
uint32_t batteryDischargeSegmentEpoch = 0;
float batteryDischargeSegmentStartPercent = -1.0f;

static void saveBatteryPowerMode();

// The wall clock as the battery model may use it: 0 until it is known to be
// real. Every battery timestamp goes through this, so a placeholder date can
// never be stored as the start of anything.
uint32_t batteryClockEpoch() {
  time_t now = time(nullptr);
  return (wallClockTrusted && now >= 1700000000) ? (uint32_t)now : 0;
}

/*
  Notices the wall clock being stepped, by watching its offset from the
  monotonic esp_timer. Called from loop() and straight after every place that
  sets the time, so nothing measures across a step before it is handled.
*/
void serviceWallClockSteps() {
  static bool primed = false;
  static int64_t lastOffset = 0;
  static bool lastTrusted = false;
  int64_t offset = (int64_t)time(nullptr) - esp_timer_get_time() / 1000000LL;
  if (!primed) {
    primed = true;
    lastOffset = offset;
    lastTrusted = wallClockTrusted;
    return;
  }
  int64_t delta = offset - lastOffset;
  bool wasTrusted = lastTrusted;
  lastOffset = offset;
  lastTrusted = wallClockTrusted;
  if (delta > -120 && delta < 120) return;
  // Before the clock was real nothing was timestamped, so there is nothing
  // to move. A real clock replaced by an untrusted one leaves the stored
  // starts on a timeline that no longer exists: drop them.
  if (!wasTrusted) return;
  bool shift = wallClockTrusted;
  auto adjust = [&](uint32_t &epoch) {
    if (!epoch) return;
    int64_t moved = (int64_t)epoch + delta;
    epoch = (shift && moved >= 1700000000LL) ? (uint32_t)moved : 0;
  };
  adjust(batteryDischargeSegmentEpoch);
  adjust(batterySinceFullEpoch);
  adjust(batteryPowerModeChangedEpoch);
  saveBatteryDischargeModel();
  saveBatterySinceFull();
  saveBatteryPowerMode();
  Serial.printf("Clock: stepped %+lld s; battery timestamps %s\n",
                (long long)delta, shift ? "moved with it" : "dropped");
}

static void saveBatteryPowerMode() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putBool("batModeKnown", batteryPowerModeKnown);
  preferences.putBool("batModePlug", batteryPowerModeCharging);
  preferences.putULong("batModeAt", batteryPowerModeChangedEpoch);
  preferences.putFloat("batModePct", batteryPowerModeStartPercent);
  preferences.end();
}

void saveBatterySinceFull() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putBool("fullChgOk", batterySinceFullKnown);
  preferences.putULong("fullChgAt", batterySinceFullEpoch);
  preferences.putFloat("fullChgPct", batterySinceFullStartPercent);
  preferences.end();
}

void saveBatteryDischargeModel() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putFloat("dsgPct", batteryDischargePercentTotal);
  preferences.putFloat("dsgHours", batteryDischargeHoursTotal);
  preferences.putBool("dsgOpen", batteryDischargeSegmentActive);
  preferences.putULong("dsgAt", batteryDischargeSegmentEpoch);
  preferences.putFloat("dsgStart", batteryDischargeSegmentStartPercent);
  preferences.end();
}

/*
  A segment opens when the charging state drops. updateChargingState() holds
  "charging" through a completed charge (full and steady), so that drop is a
  real unplug and the segment counts from its first minute. 5.85-5.98 also
  waited for the battery to fall below 3.97 V before learning it, which from
  a full charge took most of a day; the charging state already answers the
  question that wait was asking.
*/
void startBatteryDischargeSegment(float percent, uint32_t epoch) {
  if (percent < 0.0f) percent = readBatteryPercent();
  batteryDischargeSegmentActive = percent >= 0.0f;
  batteryDischargeSegmentEpoch = epoch;
  batteryDischargeSegmentStartPercent = percent;
  saveBatteryDischargeModel();
  Serial.printf("Battery model: discharge segment started at %.2f%%, epoch=%lu\n",
                percent, (unsigned long)epoch);
}

void discardBatteryDischargeSegment() {
  batteryDischargeSegmentActive = false;
  batteryDischargeSegmentEpoch = 0;
  batteryDischargeSegmentStartPercent = -1.0f;
  saveBatteryDischargeModel();
}

void closeBatteryDischargeSegment(float percent, uint32_t epoch) {
  if (!batteryDischargeSegmentActive) return;
  float dropped = batteryDischargeSegmentStartPercent - percent;
  float hours = batteryDischargeSegmentEpoch && epoch >= batteryDischargeSegmentEpoch
    ? (float)(epoch - batteryDischargeSegmentEpoch) / 3600.0f : 0.0f;
  // Very short/no-change segments are mostly fuel-gauge relaxation. Excluding
  // both their time and their percentage keeps them from slowing the learned
  // rate simply because the charger was connected again a few minutes later.
  if (dropped >= 0.1f && hours >= 0.1f) {
    batteryDischargePercentTotal += dropped;
    batteryDischargeHoursTotal += hours;
    Serial.printf("Battery model: closed %.2f%% over %.2fh; totals %.2f%% / %.2fh\n",
                  dropped, hours, batteryDischargePercentTotal,
                  batteryDischargeHoursTotal);
  } else {
    Serial.printf("Battery model: discarded short segment %.2f%% over %.2fh\n",
                  dropped, hours);
  }
  batteryDischargeSegmentActive = false;
  batteryDischargeSegmentEpoch = 0;
  batteryDischargeSegmentStartPercent = -1.0f;
  saveBatteryDischargeModel();
}

/*
  Repairs/opens the active segment once wall time is available. It also
  migrates a 5.71 since-full baseline into the new model on the first 5.72
  boot, so already-collected discharge data is not thrown away.
*/
static void serviceBatteryDischargeSegment(bool chargerConnected, float percent,
                                           uint32_t epoch) {
  if (percent < 0.0f || !epoch) return;
  if (chargerConnected) {
    // A reboot may have happened after the cable was connected but before the
    // old firmware observed that transition. Its stored interval now contains
    // an unknown amount of charging time, so it cannot safely be learned.
    if (batteryDischargeSegmentActive) discardBatteryDischargeSegment();
    return;
  }

  if (!batteryDischargeSegmentActive) {
    if (batteryDischargePercentTotal == 0.0f &&
        batteryDischargeHoursTotal == 0.0f && batterySinceFullKnown &&
        batterySinceFullEpoch && epoch >= batterySinceFullEpoch &&
        batterySinceFullStartPercent >= percent) {
      batteryDischargeSegmentActive = true;
      batteryDischargeSegmentEpoch = batterySinceFullEpoch;
      batteryDischargeSegmentStartPercent = batterySinceFullStartPercent;
      saveBatteryDischargeModel();
      Serial.println("Battery model: migrated the existing full-charge segment");
    } else {
      startBatteryDischargeSegment(percent, epoch);
    }
    return;
  }

  if (!batteryDischargeSegmentEpoch ||
      epoch < batteryDischargeSegmentEpoch ||
      percent > batteryDischargeSegmentStartPercent + 1.0f) {
    // No valid clock at the original unplug, a clock correction backwards, or
    // a level increase while the firmware was not watching means the boundary
    // is unknowable. Preserve completed history and start clean from now.
    startBatteryDischargeSegment(percent, epoch);
  }
}

static void currentBatteryDischargeTotals(float percent, uint32_t epoch,
                                          float &dropped, float &hours) {
  dropped = batteryDischargePercentTotal;
  hours = batteryDischargeHoursTotal;
  if (!batteryDischargeSegmentActive || !batteryDischargeSegmentEpoch ||
      epoch < batteryDischargeSegmentEpoch || percent < 0.0f) return;
  float activeDrop = batteryDischargeSegmentStartPercent - percent;
  float activeHours = (float)(epoch - batteryDischargeSegmentEpoch) / 3600.0f;
  if (activeDrop >= 0.1f && activeHours >= 0.1f) {
    dropped += activeDrop;
    hours += activeHours;
  }
}

void resetBatteryDischargeLearning() {
  batteryDischargePercentTotal = 0.0f;
  batteryDischargeHoursTotal = 0.0f;
  batteryDischargeSegmentActive = false;
  batteryDischargeSegmentEpoch = 0;
  batteryDischargeSegmentStartPercent = -1.0f;

  if (!chargingState) {
    startBatteryDischargeSegment(readBatteryPercent(), batteryClockEpoch());
  } else {
    saveBatteryDischargeModel();
  }
  scheduleBatteryHistorySave();
  Serial.println("Battery model: learned discharge average reset by user");
}

void resetBatteryMeasurementWindow(bool chargerConnected) {
  batteryPowerModeKnown = true;
  batteryPowerModeCharging = chargerConnected;
  batteryPowerModeChangedEpoch = batteryClockEpoch();
  batteryPowerModeStartPercent = readBatteryPercent();
  saveBatteryPowerMode();
  Serial.printf("Battery hour reset: charger=%s level=%.2f%% epoch=%lu\n",
                chargerConnected ? "connected" : "removed",
                batteryPowerModeStartPercent,
                (unsigned long)batteryPowerModeChangedEpoch);
}

static bool batteryPercentAtEpoch(uint32_t targetEpoch, uint32_t minimumEpoch,
                                  float &percent) {
  BatteryHistorySample before = {};
  BatteryHistorySample after = {};
  bool haveBefore = false;
  bool haveAfter = false;

  auto consider = [&](uint32_t epoch, float samplePercent) {
    if (!epoch || epoch < minimumEpoch) return;
    if (epoch <= targetEpoch && (!haveBefore || epoch > before.epoch)) {
      before = {epoch, samplePercent};
      haveBefore = true;
    }
    if (epoch >= targetEpoch && (!haveAfter || epoch < after.epoch)) {
      after = {epoch, samplePercent};
      haveAfter = true;
    }
  };

  if (batteryPowerModeChangedEpoch >= minimumEpoch &&
      batteryPowerModeStartPercent >= 0.0f) {
    consider(batteryPowerModeChangedEpoch, batteryPowerModeStartPercent);
  }
  for (uint8_t i = 0; i < batteryHistory.count && i < 49; i++) {
    const BatteryHistorySample &sample = batteryHistory.samples[i];
    consider(sample.epoch, sample.percent);
  }

  if (haveBefore && haveAfter) {
    if (before.epoch == after.epoch) {
      percent = before.percent;
    } else {
      float position = (float)(targetEpoch - before.epoch) /
                       (float)(after.epoch - before.epoch);
      percent = before.percent + (after.percent - before.percent) * position;
    }
    return true;
  }
  const uint32_t tolerance = BATTERY_SAMPLE_INTERVAL_SEC + 15UL * 60UL;
  if (haveBefore && targetEpoch - before.epoch <= tolerance) {
    percent = before.percent;
    return true;
  }
  if (haveAfter && after.epoch - targetEpoch <= tolerance) {
    percent = after.percent;
    return true;
  }
  return false;
}

static bool batterySampleAtOrBefore(uint32_t epoch, BatteryHistorySample &found) {
  bool have = false;
  for (uint8_t i = 0; i < batteryHistory.count && i < 49; i++) {
    const BatteryHistorySample &sample = batteryHistory.samples[i];
    if (!sample.epoch || sample.epoch > epoch) continue;
    if (!have || sample.epoch > found.epoch) {
      found = sample;
      have = true;
    }
  }
  return have;
}

/*
  "Until empty" before the learned model qualifies (0.3% over half an hour):
  the measured drop once there is any, and the fuel gauge's own rate in the
  first minutes after unplugging, rather than "Collecting data".
*/
static void applyQuickBatteryEstimate(BatteryMetrics &metrics, float dropped, float hours) {
  if (metrics.percent <= 0.0f || !isnan(metrics.estimatedHours)) return;
  float rate = NAN;
  if (dropped >= 0.1f && hours >= 0.1f) {
    rate = dropped / hours;
    if (isnan(metrics.learnedDischargePerHour)) metrics.learnedDischargePerHour = rate;
  } else if (!metrics.chargerConnected && metrics.ratePerHour < -0.05f) {
    rate = -metrics.ratePerHour;
  }
  if (rate > 0.0f) metrics.estimatedHours = metrics.percent / rate;
}

BatteryMetrics currentBatteryMetrics() {
  BatteryMetrics metrics;
  metrics.chargerConnected = updateChargingState();
  metrics.percent = readBatteryPercent();
  metrics.voltage = readBatteryVoltage();
  metrics.ratePerHour = readBatteryRatePerHour();
  if (batteryDischargePercentTotal > 0.0f && batteryDischargeHoursTotal > 0.0f) {
    metrics.learnedDischargePerHour =
      batteryDischargePercentTotal / batteryDischargeHoursTotal;
  }
  uint32_t trustedNow = batteryClockEpoch();
  if (metrics.percent < 0.0f || !trustedNow) {
    applyQuickBatteryEstimate(metrics, 0.0f, 0.0f);
    return metrics;
  }
  time_t nowTime = (time_t)trustedNow;

  if (!batteryPowerModeKnown || !batteryPowerModeChangedEpoch) {
    resetBatteryMeasurementWindow(metrics.chargerConnected);
  }

  BatteryHistorySample day = {};
  uint32_t nowEpoch = (uint32_t)nowTime;
  if (batterySinceFullKnown && !batterySinceFullEpoch) {
    // The unplug happened before the clock was valid. Start the elapsed clock
    // as soon as wall time becomes available instead of leaving it at zero
    // forever; the estimate remains conservative because that lost interval
    // is not invented.
    batterySinceFullEpoch = nowEpoch;
    saveBatterySinceFull();
  }
  if (batteryPowerModeChangedEpoch &&
      nowEpoch >= batteryPowerModeChangedEpoch + 3600UL) {
    float hourPercent = NAN;
    if (batteryPercentAtEpoch(nowEpoch - 3600UL,
                              batteryPowerModeChangedEpoch, hourPercent)) {
      metrics.change1h = metrics.percent - hourPercent;
    }
  }
  if (batterySampleAtOrBefore(nowEpoch - 86400UL, day)) {
    metrics.change24h = metrics.percent - day.percent;
  }

  /*
    Time since last full charge. A valid baseline only exists after unplugging
    a battery which reached 100%. Connecting a charger clears the previous
    baseline immediately; only another full-charge unplug starts a new one.
  */
  metrics.sinceFullKnown = batterySinceFullKnown;
  metrics.sinceFullHours = 0.0f;
  if (batterySinceFullKnown && batterySinceFullEpoch && nowEpoch >= batterySinceFullEpoch) {
    metrics.sinceFullHours = (float)(nowEpoch - batterySinceFullEpoch) / 3600.0f;
  }

  /*
    One estimator only: all valid unplugged segments, including the active
    one, contribute percentage consumed / hours discharging. Charging pauses
    the model rather than erasing it. With at least 30 minutes and 0.3% of
    evidence, current percentage divided by that long-term rate is the time to
    empty if unplugged now. The old one-hour fallback is intentionally gone.
  */
  serviceBatteryDischargeSegment(metrics.chargerConnected, metrics.percent, nowEpoch);
  float modelDrop = 0.0f;
  float modelHours = 0.0f;
  currentBatteryDischargeTotals(metrics.percent, nowEpoch, modelDrop, modelHours);
  if (modelDrop > 0.0f && modelHours > 0.0f) {
    metrics.learnedDischargePerHour = modelDrop / modelHours;
  }
  if (modelDrop >= 0.3f && modelHours >= 0.5f) {
    if (metrics.learnedDischargePerHour > 0.0f) {
      metrics.estimatedHours = metrics.percent / metrics.learnedDischargePerHour;
    }
  }
  if (isnan(metrics.estimatedHours)) {
    float quickDrop = 0.0f;
    float quickHours = 0.0f;
    currentBatteryDischargeTotals(metrics.percent, nowEpoch, quickDrop, quickHours);
    applyQuickBatteryEstimate(metrics, quickDrop, quickHours);
  }
  return metrics;
}
