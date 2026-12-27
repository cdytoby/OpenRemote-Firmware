#include "power/charging_state.h"

#include <Arduino.h>

#include "hardware/pins.h"
#include "power/battery_gauge.h"
#include "power/battery_log.h"
#include "power/battery_statistics.h"
#include "settings/settings_scheduler.h"

static const uint16_t CHARGE_STATE_DEBOUNCE_MS = 300;

bool chargingState = false;
static bool chargingCandidate = false;
static unsigned long chargingCandidateSinceMs = 0;
unsigned long chargingAnimationStartMs = 0;

/*
  Rev 6 has no pin that reports USB power, so a completed charge and an
  unplugged cable look the same on CRG_STAT and a full battery is held at
  "charging" by the fuel gauge until its rate turns negative - which can take a
  minute or so after unplugging, and is accepted as it is.

  Do not use RXD0 as a VBUS signal. The USB bridge is powered only from USB, so
  it looked like one, but measured unplugged the line stays high: the ESP32's
  TXD back-powers the CH340C through its RXD.
*/
bool updateChargingState() {
  unsigned long now = millis();
  bool rawCharging = digitalRead(PIN_CHARGE_STATUS) == LOW;
  bool chargerConnected = rawCharging;

  // CRG_STAT becomes high-impedance both when USB is removed and when the
  // TP4056 completes a charge. Retain the connected state at a full, stable
  // battery; after unplugging, the MAX17048 negative rate releases it.
  if (!rawCharging && (chargingState || batteryPowerModeCharging)) {
    float percent = readBatteryPercent();
    float rate = readBatteryRatePerHour();
    chargerConnected = percent >= 99.0f &&
      (isnan(rate) || rate >= -0.02f);
  }

  // Notes when the battery is seen at full while genuinely charging,
  // for the unplug transition below to recognise as a full charge. Checked
  // at most once a second - this runs on every loop() tick via
  // refreshStatusPill(), and a full charge is not a thing that needs to be
  // caught within milliseconds of happening.
  static unsigned long nextFullCheckMs = 0;
  if (chargingState && (int32_t)(now - nextFullCheckMs) >= 0) {
    nextFullCheckMs = now + 1000UL;
    if (readBatteryPercent() >= 99.95f) batteryReachedFullThisSession = true;
  }

  if (chargerConnected != chargingCandidate) {
    chargingCandidate = chargerConnected;
    chargingCandidateSinceMs = now;
  }

  if (chargingCandidate != chargingState &&
      (uint32_t)(now - chargingCandidateSinceMs) >= CHARGE_STATE_DEBOUNCE_MS) {
    bool wasCharging = chargingState;
    chargingState = chargingCandidate;
    Serial.printf("Charging state: %s\n", chargingState ? "charging" : "not charging");
    batteryLog(chargingState ? "charger-on" : "charger-off");
    if (chargingState) chargingAnimationStartMs = now;
    resetBatteryMeasurementWindow(chargingState);

    /*
      A full-charge unplug starts the visible since-full counter. A partial
      recharge makes that uninterrupted counter unusable, so its unplug resets
      the visible statistic to zero. The segmented discharge model is separate:
      it closes before charging and resumes with all completed history afterward.
    */
    if (wasCharging && !chargingState) {
      uint32_t epoch = batteryClockEpoch();
      if (batteryReachedFullThisSession) {
        batterySinceFullKnown = true;
        batterySinceFullEpoch = epoch;
        batterySinceFullStartPercent = 100.0f;
        Serial.println("Battery: full-charge discharge counter started");
      } else {
        batterySinceFullKnown = false;
        batterySinceFullEpoch = 0;
        batterySinceFullStartPercent = -1.0f;
        Serial.println("Battery: partial recharge reset full-charge counter to zero");
      }
      saveBatterySinceFull();
      startBatteryDischargeSegment(readBatteryPercent(), epoch);
      batteryReachedFullThisSession = false;
    } else if (!wasCharging && chargingState) {
      closeBatteryDischargeSegment(readBatteryPercent(), batteryClockEpoch());
      // The old discharge is no longer uninterrupted from a full charge.
      // Clear it immediately so the Battery page reads zero throughout the
      // new charging session, whether this charge later reaches 100% or not.
      batterySinceFullKnown = false;
      batterySinceFullEpoch = 0;
      batterySinceFullStartPercent = -1.0f;
      saveBatterySinceFull();
      batteryReachedFullThisSession = false;   // a fresh session to watch
      // Flash is only ever erased over this cable, so this copy is the one that
      // a complete installation of the firmware brings back.
      scheduleBatteryHistorySave();
    }
  }
  return chargingState;
}

void initialiseChargingState() {
  bool rawCharging = digitalRead(PIN_CHARGE_STATUS) == LOW;
  float percent = readBatteryPercent();
  float rate = readBatteryRatePerHour();
  bool chargerConnected = rawCharging;
  if (!rawCharging && batteryPowerModeKnown && batteryPowerModeCharging) {
    chargerConnected = percent >= 99.0f &&
      (isnan(rate) || rate >= -0.02f);
  }
  chargingState = chargerConnected;
  chargingCandidate = chargerConnected;
  chargingCandidateSinceMs = millis();
  if (!batteryPowerModeKnown || batteryPowerModeCharging != chargerConnected) {
    resetBatteryMeasurementWindow(chargerConnected);
  }
  if (chargerConnected && batterySinceFullKnown) {
    batterySinceFullKnown = false;
    batterySinceFullEpoch = 0;
    batterySinceFullStartPercent = -1.0f;
    saveBatterySinceFull();
  }
  if (chargerConnected && batteryDischargeSegmentActive) {
    // We do not know how long this boot-time charging session has already
    // lasted, so the stored open segment cannot be closed at a trustworthy
    // boundary. Completed earlier segments remain intact.
    discardBatteryDischargeSegment();
  }
  // A reboot mid-charge should not lose a full charge that already happened.
  batteryReachedFullThisSession = chargerConnected && percent >= 99.95f;
}
