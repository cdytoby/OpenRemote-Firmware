#include "power/battery_log.h"

#include <Arduino.h>
#include <SD.h>

#include "bluetooth/bluetooth_connection.h"
#include "power/battery_gauge.h"
#include "power/battery_statistics.h"
#include "power/bluetooth_idle.h"
#include "power/charging_state.h"
#include "power/display_sleep.h"
#include "power/power_history.h"
#include "power/power_profiling.h"
#include "storage/sd_card.h"

static const size_t BATTERY_LOG_MAX_BYTES = 256UL * 1024UL;
static const uint32_t BATTERY_LOG_SAMPLE_MS = 10UL * 60UL * 1000UL;

void batteryLog(const char *event, const char *detail) {
  powerHistoryEvent(event);
  if (!sdReady) return;
  float percent = readBatteryPercent();
  float voltage = readBatteryVoltage();
  float rate = readBatteryRatePerHour();
  char line[192];
  snprintf(line, sizeof(line), "%lu,%lu,%s,%.2f,%d,%.2f,%d,%s\n",
           (unsigned long)batteryClockEpoch(), (unsigned long)(millis() / 1000UL),
           event, percent, voltage > 0.0f ? (int)roundf(voltage * 1000.0f) : -1,
           isnan(rate) ? 0.0f : rate, chargingState ? 1 : 0, detail ? detail : "");
  File log = SD.open(BATTERY_LOG_PATH, FILE_APPEND);
  if (!log) return;
  if (log.size() >= BATTERY_LOG_MAX_BYTES) {
    log.close();
    SD.remove(BATTERY_LOG_OLD_PATH);
    SD.rename(BATTERY_LOG_PATH, BATTERY_LOG_OLD_PATH);
    log = SD.open(BATTERY_LOG_PATH, FILE_APPEND);
    if (!log) return;
  }
  if (log.size() == 0) {
    log.print("epoch,uptime_s,event,percent,millivolts,rate_pct_per_h,charging,detail\n");
  }
  log.print(line);
  log.close();
}

/*
  Bluetooth link up/down, for the battery log. The callbacks run on the BLE
  host task, which must not touch the SD card, so they only count; loop()
  writes the line. 6.00's first real light sleep saw the Chromecast drop the
  link after four minutes of BLE idle with no record of it anywhere.
*/
volatile uint32_t bleLinkEventsForLog = 0;

void serviceBluetoothLinkLog() {
  static uint32_t logged = 0;
  if (logged == bleLinkEventsForLog) return;
  logged = bleLinkEventsForLog;
  batteryLog(bleConnected ? "ble-link-up" : "ble-link-down",
             bleConnectedIdleActive ? "in ble-idle" : displaySleeping ? "screen off" : "awake");
}

void serviceBatteryLog(unsigned long now) {
  static unsigned long nextSampleMs = 0;
  if (nextSampleMs && (int32_t)(now - nextSampleMs) < 0) return;
  bool first = nextSampleMs == 0;
  nextSampleMs = now + BATTERY_LOG_SAMPLE_MS;
  if (first) return;
  if (!bleConnectedIdleActive) {
    batteryLog("sample", displaySleeping ? "screen-off" : "awake");
    return;
  }
  char detail[32];
  snprintf(detail, sizeof(detail), "ble-idle sleep=%d%%", pmLightSleepPercentSinceLast());
  batteryLog("sample", detail);
}
