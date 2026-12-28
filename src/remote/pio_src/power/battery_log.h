#pragma once

#include <Arduino.h>

/*
  The battery log (5.97). One CSV line per power event, so a night's drain
  can be attributed to deep sleep, light sleep, Bluetooth idle or wakes:

    epoch,uptime_s,event,percent,millivolts,rate_pct_per_h,charging,detail

  epoch is the trusted wall clock, 0 until NTP or the user has set
  it. The file is opened, appended and closed per line, so nothing is lost
  when the remote goes to sleep straight afterwards.
*/
static const char *const BATTERY_LOG_PATH = "/logs/battery.csv";
static const char *const BATTERY_LOG_OLD_PATH = "/logs/battery.prev.csv";

extern volatile uint32_t bleLinkEventsForLog;

void batteryLog(const char *event, const char *detail = "");
void serviceBluetoothLinkLog();
void serviceBatteryLog(unsigned long now);
