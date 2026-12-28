#pragma once

#include <Arduino.h>

static const uint32_t BATTERY_SAMPLE_INTERVAL_SEC = 30UL * 60UL;
static const char *const BATTERY_HISTORY_PATH = "/logs/battery-history.json";

struct BatteryHistorySample {
  uint32_t epoch;
  float percent;
};

struct BatteryHistoryStore {
  uint32_t magic;
  uint8_t count;
  uint8_t next;
  uint16_t reserved;
  BatteryHistorySample samples[49];
};

extern BatteryHistoryStore batteryHistory;
extern unsigned long nextBatteryHistoryCheckMs;

void loadBatteryHistory();
void serviceBatteryHistory(unsigned long now, bool force = false);
void loadBatteryHistoryFromCard();
bool saveBatteryHistoryToCard();
