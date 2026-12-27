#include "power/power_history.h"

#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>

#include "bluetooth/bluetooth_connection.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/battery_gauge.h"
#include "power/battery_log.h"
#include "power/battery_statistics.h"
#include "power/bluetooth_idle.h"
#include "power/charging_state.h"
#include "power/display_sleep.h"
#include "power/power_profiling.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "widgets/power_widget.h"

/* ------------------------------------------------------- power history *
   What the Power widget draws (power_widget.h): estimated current and the
   power state, one point per change, in PSRAM. Points are taken every
   second while awake and every 30 s in BLE idle - plain RAM writes, never
   the SD card and never a wake-up - and at every logged power event. A
   deep sleep wipes RAM, so the last week is rebuilt from the battery log
   (see PowerSeed).

   The milliamps are a model, not a measurement: Rev 6 has no current sense.
   The figures below are rounded datasheet values checked against what the
   battery log showed (about 1.5 %/h, ~30 mA, in BLE idle with the CPU never
   sleeping; 6-13 %/h with the screen and Wi-Fi on).
 * ---------------------------------------------------------------------- */
static const float POWER_MA_AWAKE_BASE = 50.0f;      // 240 MHz, LCD controller, touch, SD idle
static const float POWER_MA_BACKLIGHT_FULL = 85.0f;  // both backlights at 100%
static const float POWER_MA_SCREEN_OFF_AWAKE = 42.0f;
static const float POWER_MA_WIFI = 70.0f;
static const float POWER_MA_WIFI_KEPT = 20.0f;       // associated, modem sleep, CPU awake
static const float POWER_MA_WIFI_KEPT_IDLE = 4.0f;   // ... CPU light-sleeping between beacons
static const float POWER_MA_BLE_LINK = 2.0f;
static const float POWER_MA_CPU_MAX = 45.0f;         // BLE idle time held at 240 MHz
static const float POWER_MA_CPU_80 = 20.0f;          // ... at 80 MHz, awake
static const float POWER_MA_LIGHT_SLEEP = 1.8f;      // CPU stopped, XTAL kept up for BLE
static const float POWER_MA_DEEP_SLEEP = 0.25f;
static const float POWER_MA_BLE_IDLE_GUESS = 6.0f;   // until the first 30 s window

/*
  A week of history (6.05). Points are kept only on a change, BLE idle is
  averaged over 30 s windows, and the awake estimate only moves with the
  screen, brightness and radios - a week fits comfortably in 32768 points,
  256 KB of PSRAM.
*/
static const uint32_t POWER_HISTORY_CAPACITY = 32768;
static const uint32_t POWER_BLE_IDLE_WINDOW_MS = 30000UL;

struct PowerRing {
  PowerPoint *points;
  uint32_t start;   // index of the oldest point
  uint32_t count;
};

static PowerRing powerHistory = {};

static void startPowerSeed(uint32_t now);

// Appends with the history's rules: a point only on a change, time never
// running backwards. False if the ring could not be allocated.
static bool pushPowerPoint(PowerRing &ring, uint32_t t, uint16_t mA10, uint8_t category,
                           uint8_t charging, uint8_t percent) {
  if (!ring.points) {
    ring.points = (PowerPoint *)ps_malloc(POWER_HISTORY_CAPACITY * sizeof(PowerPoint));
    if (!ring.points) return false;
    ring.start = ring.count = 0;
  }
  if (ring.count) {
    PowerPoint &last = ring.points[(ring.start + ring.count - 1) % POWER_HISTORY_CAPACITY];
    // A clock stepping backwards would fold the history over itself; hold
    // the new point at the last time instead.
    if (t < last.t) t = last.t;
    // Nothing worth a point: same state, within 3% (or 0.2 mA), and the
    // battery level has not moved a whole percent.
    if (last.category == category && last.charging == charging &&
        abs((int)mA10 - (int)last.mA10) <= max(2, (int)last.mA10 * 3 / 100) &&
        (percent == POWER_PERCENT_UNKNOWN || last.percent == POWER_PERCENT_UNKNOWN ||
         abs((int)percent - (int)last.percent) < 1)) return true;
    if (t == last.t) {
      last.mA10 = mA10;
      last.category = category;
      last.charging = charging;
      last.percent = percent;
      return true;
    }
  }
  if (ring.count == POWER_HISTORY_CAPACITY) {
    ring.start = (ring.start + 1) % POWER_HISTORY_CAPACITY;
    ring.count--;
  }
  PowerPoint &point = ring.points[(ring.start + ring.count) % POWER_HISTORY_CAPACITY];
  point.t = t;
  point.mA10 = mA10;
  point.category = category;
  point.charging = charging;
  point.percent = percent;
  ring.count++;
  return true;
}

/*
  Rebuilding from the log after a reboot or deep sleep. A week of log is up
  to half a megabyte (battery.prev.csv then battery.csv), so it is read 8 KB
  per loop pass rather than all at once - waking and the first frame are
  never held up - into a ring of its own, then joined in front of whatever
  was recorded live meanwhile. Starts on the first point with a trusted
  clock: at boot after a deep sleep, or once NTP lands after a cold start.
*/
static struct PowerSeed {
  bool started;
  bool active;
  uint8_t file;        // 0 = battery.prev.csv, 1 = battery.csv
  uint32_t offset;
  uint32_t end;        // the file's size when the seed began; later lines are live
  uint32_t since;
  uint8_t category;
  float mA;
  PowerRing ring;
  char carry[192];     // a line split across two slices
  size_t carryLength;
  uint32_t lines;
} powerSeed = {};

static float bleIdleEstimateMa(float sleepShare, float cpuMaxShare) {
  float awake80 = 1.0f - sleepShare - cpuMaxShare;
  if (awake80 < 0.0f) awake80 = 0.0f;
  return sleepShare * POWER_MA_LIGHT_SLEEP + cpuMaxShare * POWER_MA_CPU_MAX +
         awake80 * POWER_MA_CPU_80 + POWER_MA_BLE_LINK;
}

static float awakeEstimateMa() {
  float mA = displaySleeping ? POWER_MA_SCREEN_OFF_AWAKE
    : POWER_MA_AWAKE_BASE + POWER_MA_BACKLIGHT_FULL * brightness / 100.0f;
  if (WiFi.getMode() != WIFI_OFF) {
    mA += wifiKeepAliveWanted() && !webConfigQrPageActive() ? POWER_MA_WIFI_KEPT : POWER_MA_WIFI;
  }
  if (bleConnected) mA += POWER_MA_BLE_LINK;
  return mA;
}

static uint16_t powerMa10(float mA) {
  return (uint16_t)constrain(lroundf(mA * 10.0f), 1L, 65000L);
}

static uint8_t powerPercentNow() {
  float percent = readBatteryPercent();
  return percent < 0.0f ? POWER_PERCENT_UNKNOWN : (uint8_t)lroundf(percent);
}

static void appendPowerPoint(uint32_t t, float mA, uint8_t category, bool charging) {
  if (!t || category >= POWER_CAT_COUNT) return;
  if (!powerSeed.started) startPowerSeed(t);
  pushPowerPoint(powerHistory, t, powerMa10(mA), category, charging ? 1 : 0, powerPercentNow());
}

static bool powerHistoryAt(uint32_t index, PowerPoint &out) {
  if (!powerHistory.points || index >= powerHistory.count) return false;
  out = powerHistory.points[(powerHistory.start + index) % POWER_HISTORY_CAPACITY];
  return true;
}

PowerSeries firmwarePowerSeries() {
  float percent = readBatteryPercent();
  return PowerSeries{powerHistory.count, powerHistoryAt, batteryClockEpoch(),
                     percent < 0.0f ? NAN : percent};
}

static float lastBleIdleEstimateMa = POWER_MA_BLE_IDLE_GUESS;

// A logged power event, as a point. Called by batteryLog() for every event.
void powerHistoryEvent(const char *event) {
  uint32_t t = batteryClockEpoch();
  if (!t) return;
  if (strcmp(event, "deep-sleep") == 0) {
    appendPowerPoint(t, POWER_MA_DEEP_SLEEP, POWER_CAT_DEEP, chargingState);
  } else if (strcmp(event, "light-sleep") == 0) {
    appendPowerPoint(t, POWER_MA_LIGHT_SLEEP, POWER_CAT_LIGHT, chargingState);
  } else if (strcmp(event, "ble-idle") == 0) {
    appendPowerPoint(t, lastBleIdleEstimateMa, POWER_CAT_LIGHT, chargingState);
  } else if (strcmp(event, "sample") != 0) {
    appendPowerPoint(t, awakeEstimateMa(), POWER_CAT_IN_USE, chargingState);
  }
}

void servicePowerHistory(unsigned long now) {
  static unsigned long nextMs = 0;
  static PmWindow window = {};
  if ((int32_t)(now - nextMs) < 0) return;
  uint32_t t = batteryClockEpoch();
  if (bleConnectedIdleActive) {
    nextMs = now + POWER_BLE_IDLE_WINDOW_MS;
    float sleepShare, cpuMaxShare;
    if (pmWindowShares(window, sleepShare, cpuMaxShare)) {
      lastBleIdleEstimateMa = bleIdleEstimateMa(sleepShare, cpuMaxShare);
      if (WiFi.getMode() != WIFI_OFF) lastBleIdleEstimateMa += POWER_MA_WIFI_KEPT_IDLE;
    }
    appendPowerPoint(t, lastBleIdleEstimateMa, POWER_CAT_LIGHT, chargingState);
  } else {
    nextMs = now + 1000UL;
    window.totalUs = 0;   // the next BLE-idle window starts fresh
    appendPowerPoint(t, awakeEstimateMa(), POWER_CAT_IN_USE, chargingState);
  }
}

static void startPowerSeed(uint32_t now) {
  powerSeed.started = true;
  if (!sdReady || !now) return;
  powerSeed.active = true;
  powerSeed.file = 0;
  powerSeed.offset = 0;
  powerSeed.end = 0;
  powerSeed.since = now - POWER_RANGE_SECONDS[POWER_RANGE_COUNT - 1];
  powerSeed.category = POWER_CAT_IN_USE;
  powerSeed.mA = POWER_MA_AWAKE_BASE;
  powerSeed.carryLength = 0;
  powerSeed.lines = 0;
  powerSeed.ring.start = powerSeed.ring.count = 0;
}

// One log line into the seed ring, in the state its event leaves the remote in.
static void seedPowerLine(char *line) {
  // epoch,uptime_s,event,percent,millivolts,rate_pct_per_h,charging,detail
  char *fields[8] = {};
  uint8_t count = 0;
  for (char *p = line; count < 8; ) {
    fields[count++] = p;
    char *comma = strchr(p, ',');
    if (!comma) break;
    *comma = 0;
    p = comma + 1;
  }
  if (count < 7) return;
  uint32_t t = strtoul(fields[0], nullptr, 10);
  if (!t || t < powerSeed.since) return;
  const char *event = fields[2];
  bool charging = fields[6][0] == '1';
  const char *detail = count > 7 ? fields[7] : "";
  uint8_t &category = powerSeed.category;
  float &mA = powerSeed.mA;
  float screenOn = POWER_MA_AWAKE_BASE + POWER_MA_BACKLIGHT_FULL * brightness / 100.0f;
  if (strcmp(event, "deep-sleep") == 0) { category = POWER_CAT_DEEP; mA = POWER_MA_DEEP_SLEEP; }
  else if (strcmp(event, "light-sleep") == 0) { category = POWER_CAT_LIGHT; mA = POWER_MA_LIGHT_SLEEP; }
  else if (strcmp(event, "ble-idle") == 0) { category = POWER_CAT_LIGHT; mA = POWER_MA_BLE_IDLE_GUESS; }
  else if (strcmp(event, "screen-off") == 0) { category = POWER_CAT_IN_USE; mA = POWER_MA_SCREEN_OFF_AWAKE; }
  else if (strcmp(event, "sample") == 0) {
    const char *share = strstr(detail, "sleep=");
    if (strncmp(detail, "ble-idle", 8) == 0) {
      category = POWER_CAT_LIGHT;
      int percent = share ? atoi(share + 6) : -1;
      // The log keeps only the sleep share, so time not asleep is taken as
      // the 80 MHz/240 MHz mix 5.99's PM report showed.
      if (percent >= 0) mA = bleIdleEstimateMa(percent / 100.0f, (1.0f - percent / 100.0f) * 0.5f);
    } else if (strcmp(detail, "screen-off") == 0) {
      category = POWER_CAT_IN_USE; mA = POWER_MA_SCREEN_OFF_AWAKE;
    } else {
      category = POWER_CAT_IN_USE; mA = screenOn;
    }
  } else if (strcmp(event, "ble-idle-exit") == 0 || strcmp(event, "screen-on") == 0 ||
             strcmp(event, "boot") == 0 || strcmp(event, "light-wake") == 0) {
    category = POWER_CAT_IN_USE; mA = screenOn;
  }
  // Other events (charger, Bluetooth link) keep the state and update charging.
  float percent = atof(fields[3]);
  pushPowerPoint(powerSeed.ring, t, powerMa10(mA), category, charging ? 1 : 0,
                 percent > 0.0f && percent <= 100.0f ? (uint8_t)lroundf(percent)
                                                     : POWER_PERCENT_UNKNOWN);
  powerSeed.lines++;
}

// The seed ring, then every live point after it, becomes the history.
static void finishPowerSeed() {
  powerSeed.active = false;
  if (!powerSeed.ring.points) return;
  for (uint32_t i = 0; i < powerHistory.count; i++) {
    const PowerPoint &p = powerHistory.points[(powerHistory.start + i) % POWER_HISTORY_CAPACITY];
    pushPowerPoint(powerSeed.ring, p.t, p.mA10, p.category, p.charging, p.percent);
  }
  if (powerHistory.points) free(powerHistory.points);
  powerHistory = powerSeed.ring;
  powerSeed.ring = {};
  Serial.printf("Power history: %lu log lines, %lu points\n",
                (unsigned long)powerSeed.lines, (unsigned long)powerHistory.count);
}

void servicePowerSeed() {
  if (!powerSeed.active) return;
  const char *path = powerSeed.file == 0 ? BATTERY_LOG_OLD_PATH : BATTERY_LOG_PATH;
  File log = SD.open(path, FILE_READ);
  if (!log) {
    if (powerSeed.file == 0) { powerSeed.file = 1; powerSeed.offset = 0; powerSeed.end = 0; }
    else finishPowerSeed();
    return;
  }
  if (!powerSeed.end) powerSeed.end = log.size();
  // 8 KB of PSRAM for the rebuild only, freed when it finishes.
  static const size_t chunkSize = 8192;
  static char *chunk = nullptr;
  if (!chunk) chunk = (char *)ps_malloc(chunkSize);
  if (!chunk) { log.close(); finishPowerSeed(); return; }
  size_t want = min((uint32_t)chunkSize, powerSeed.end - powerSeed.offset);
  size_t got = 0;
  if (want && log.seek(powerSeed.offset)) got = log.read((uint8_t *)chunk, want);
  log.close();
  powerSeed.offset += got;
  for (size_t i = 0; i < got; i++) {
    char c = chunk[i];
    if (c == '\n') {
      powerSeed.carry[powerSeed.carryLength] = 0;
      seedPowerLine(powerSeed.carry);
      powerSeed.carryLength = 0;
    } else if (c != '\r' && powerSeed.carryLength < sizeof(powerSeed.carry) - 1) {
      powerSeed.carry[powerSeed.carryLength++] = c;
    }
  }
  if (!got || powerSeed.offset >= powerSeed.end) {
    powerSeed.carryLength = 0;
    if (powerSeed.file == 0) { powerSeed.file = 1; powerSeed.offset = 0; powerSeed.end = 0; }
    else { finishPowerSeed(); free(chunk); chunk = nullptr; }
  }
}
