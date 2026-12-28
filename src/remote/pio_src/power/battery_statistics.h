#pragma once

#include <Arduino.h>

struct BatteryMetrics {
  float percent = -1.0f;
  float voltage = -1.0f;
  float ratePerHour = NAN;
  float change1h = NAN;
  float change24h = NAN;
  float learnedDischargePerHour = NAN;
  float estimatedHours = NAN;
  bool chargerConnected = false;
  // Time in the current uninterrupted discharge cycle after a 100% unplug.
  // A partial recharge invalidates the cycle and returns this statistic to 0.
  float sinceFullHours = NAN;
  bool sinceFullKnown = false;
};

extern bool batteryPowerModeKnown;
extern bool batteryPowerModeCharging;
extern uint32_t batteryPowerModeChangedEpoch;
extern float batteryPowerModeStartPercent;
extern bool batterySinceFullKnown;
extern uint32_t batterySinceFullEpoch;
extern float batterySinceFullStartPercent;
extern bool batteryReachedFullThisSession;
extern float batteryDischargePercentTotal;
extern float batteryDischargeHoursTotal;
extern bool batteryDischargeSegmentActive;
extern uint32_t batteryDischargeSegmentEpoch;
extern float batteryDischargeSegmentStartPercent;

uint32_t batteryClockEpoch();
void serviceWallClockSteps();
void saveBatterySinceFull();
void saveBatteryDischargeModel();
void startBatteryDischargeSegment(float percent, uint32_t epoch);
void discardBatteryDischargeSegment();
void closeBatteryDischargeSegment(float percent, uint32_t epoch);
void resetBatteryDischargeLearning();
void resetBatteryMeasurementWindow(bool chargerConnected);
BatteryMetrics currentBatteryMetrics();
