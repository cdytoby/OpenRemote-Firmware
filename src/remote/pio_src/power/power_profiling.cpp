#include "power/power_profiling.h"

#include <Arduino.h>
#include <esp_pm.h>

/*
  Cumulative time in each power-manager mode since boot, from its profiling
  counters. False without CONFIG_PM_PROFILING. This is what says whether a
  BLE-idle drain is the CPU failing to sleep or something drawing current
  while it does - the gauge cannot tell the two apart.
*/
static bool readPmModeTimes(uint64_t &sleepUs, uint64_t &cpuMaxUs, uint64_t &totalUs) {
#if CONFIG_PM_PROFILING
  // In PSRAM: internal RAM is what the Bluetooth stack runs short of.
  static const size_t dumpSize = 1536;
  static char *dump = nullptr;
  if (!dump) dump = (char *)ps_malloc(dumpSize);
  if (!dump) return false;
  FILE *stream = fmemopen(dump, dumpSize - 1, "w");
  if (!stream) return false;
  esp_pm_dump_locks(stream);
  long used = ftell(stream);
  fclose(stream);
  dump[used > 0 && used < (long)dumpSize ? used : dumpSize - 1] = 0;

  sleepUs = cpuMaxUs = totalUs = 0;
  for (char *line = strtok(dump, "\n"); line; line = strtok(nullptr, "\n")) {
    char mode[16];
    if (sscanf(line, "%15s", mode) != 1) continue;
    bool sleep = strcmp(mode, "SLEEP") == 0;
    bool cpuMax = strcmp(mode, "CPU_MAX") == 0;
    if (!sleep && !cpuMax && strcmp(mode, "APB_MIN") && strcmp(mode, "APB_MAX")) continue;
    // The frequency column is "80 M" or "240M" - padded before the M, so it
    // is one token or two. The time follows the M either way. (6.00 read it
    // as one token, skipped every 80 MHz row and always logged sleep=0%.)
    const char *freqUnit = strchr(line + strlen(mode), 'M');
    if (!freqUnit) continue;
    uint64_t timeUs = (uint64_t)strtoll(freqUnit + 1, nullptr, 10);
    totalUs += timeUs;
    if (sleep) sleepUs += timeUs;
    if (cpuMax) cpuMaxUs += timeUs;
  }
  return totalUs > 0;
#else
  (void)sleepUs; (void)cpuMaxUs; (void)totalUs;
  return false;
#endif
}

bool pmWindowShares(PmWindow &window, float &sleepShare, float &cpuMaxShare) {
  uint64_t sleepUs, cpuMaxUs, totalUs;
  if (!readPmModeTimes(sleepUs, cpuMaxUs, totalUs)) return false;
  bool valid = window.totalUs && totalUs > window.totalUs &&
               sleepUs >= window.sleepUs && cpuMaxUs >= window.cpuMaxUs;
  if (valid) {
    double span = (double)(totalUs - window.totalUs);
    sleepShare = (float)((sleepUs - window.sleepUs) / span);
    cpuMaxShare = (float)((cpuMaxUs - window.cpuMaxUs) / span);
  }
  window = {sleepUs, cpuMaxUs, totalUs};
  return valid;
}

// The battery log's "sleep=NN%": the share since the previous call, or -1.
int pmLightSleepPercentSinceLast() {
  static PmWindow window = {};
  float sleepShare = 0.0f, cpuMaxShare = 0.0f;
  if (!pmWindowShares(window, sleepShare, cpuMaxShare)) return -1;
  return (int)lroundf(sleepShare * 100.0f);
}
