#include "clock/wall_clock.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <sys/time.h>

#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "power/battery_history.h"
#include "power/battery_statistics.h"
#include "settings/user_settings.h"

static const uint32_t NTP_SYNC_TIMEOUT_MS = 60000UL;
static const uint32_t NTP_RETRY_MS = 30UL * 60UL * 1000UL;

/*
  Whether the wall clock holds the real time (5.88). time() >= 1700000000 is
  not enough: a cold boot seeds a placeholder date that passes that test, and
  the battery model measured a ~300 day "discharge" across the jump to the
  real time. Set only by NTP or the user setting the time; carried
  across deep sleep, where the RTC keeps counting, and lost on any other boot.
*/
RTC_DATA_ATTR bool rtcWallClockTrusted = false;
bool wallClockTrusted = false;

bool scheduledNtpWake = false;
bool ntpSyncPending = false;
static bool ntpConfigured = false;
unsigned long ntpSyncStartedMs = 0;
static int16_t lastNtpSyncYDay = -1;
static bool ntpFailed = false;
static unsigned long ntpFailedMs = 0;

static void setWallClockTrusted(bool trusted, const char *why);

static String clockTimezoneRule() {
  if (clockUtcOffsetMinutes == 600 &&
      (clockCityName == "Canberra" || clockCityName == "Sydney" ||
       clockCityName == "Melbourne")) {
    return OPENREMOTE_TZ;
  }
  int offset = constrain((int)clockUtcOffsetMinutes, -12 * 60, 14 * 60);
  char rule[20];
  char sign = offset >= 0 ? '-' : '+';
  offset = abs(offset);
  snprintf(rule, sizeof(rule), "UTC%c%02d:%02d", sign, offset / 60, offset % 60);
  return String(rule);
}

// 1pm on 1 January 2026 - the last-resort wall clock for a remote that has
// never had Wi-Fi and has never had its time set by hand. Depends on TZ
// already being applied by applyClockMode(), since mktime() reads it.
time_t defaultClockSeedEpoch() {
  struct tm fallback = {};
  fallback.tm_year = 2026 - 1900;
  fallback.tm_mon = 0;
  fallback.tm_mday = 1;
  fallback.tm_hour = 13;
  fallback.tm_min = 0;
  fallback.tm_sec = 0;
  fallback.tm_isdst = -1;
  return mktime(&fallback);
}

void applyClockMode(bool userSetTime) {
  String timezone = clockTimezoneRule();
  setenv("TZ", timezone.c_str(), 1);
  tzset();
  if (!clockUseInternetTime && manualClockEpoch > 0) {
    // manualClockEpoch is the moment the user set, not the time now. Writing
    // it back on every call is what made a hand-set clock jump back to that
    // moment at each WebConfig sync (applySettingsJson ends here) and at every
    // Clock settings change. Only a new time from the user, or a boot with no
    // running clock to keep, sets it.
    if (userSetTime || time(nullptr) < 1700000000) {
      timeval now = {(time_t)manualClockEpoch, 0};
      settimeofday(&now, nullptr);
      // Real only at the moment the user sets it. Restored at boot it is the
      // time they set back then, not now.
      setWallClockTrusted(userSetTime, userSetTime ? "set by hand" : "stale hand-set time");
      serviceWallClockSteps();
    }
    return;
  }
  // Internet time is the default, so on a remote where Wi-Fi has never been
  // set up this used to return immediately and leave the system clock at the
  // epoch forever - the status bar just showed "--:--" and every date-aware
  // feature had nothing to work with. NTP still overwrites whatever is seeded
  // here the moment a real sync succeeds, so seeding costs nothing: keep an
  // already-valid clock, otherwise fall back to the last manually-set time,
  // otherwise to the fixed 1pm 2026-01-01 default.
  if (time(nullptr) >= 1700000000) return;
  time_t seed = manualClockEpoch > 0 ? (time_t)manualClockEpoch : defaultClockSeedEpoch();
  timeval seeded = {seed, 0};
  settimeofday(&seeded, nullptr);
  setWallClockTrusted(false, "boot placeholder");
  serviceWallClockSteps();
}

static void setWallClockTrusted(bool trusted, const char *why) {
  if (trusted != wallClockTrusted) {
    Serial.printf("Clock: %s (%s)\n", trusted ? "real time" : "not yet real", why);
  }
  wallClockTrusted = trusted;
  rtcWallClockTrusted = trusted;
}

void requestInternetTimeSync() {
  if (!clockUseInternetTime) return;
  if (!hasAnyWifiProfile()) return;
  // Internet time manages its own brief Wi-Fi use (the Clock page's own
  // copy promises "Wi-Fi turns on only while time syncs"), so grant it here
  // rather than requiring the user's separate Wi-Fi toggle to already be on
  // - startNetworkStack() itself refuses to do anything while wifiOn is
  // false, which silently broke every scheduled/boot sync whenever the
  // user's Wi-Fi toggle happened to be off. hasAnyWifiProfile()/
  // ensureSelectedWifiProfile() (rather than hasSelectedWifiProfile()) so a
  // saved network that just isn't the current "selection" still works -
  // startNetworkStack() only calls WiFi.begin() once something is selected.
  wifiOn = true;
  ensureSelectedWifiProfile();
  ntpSyncPending = true;
  ntpConfigured = false;
  ntpSyncStartedMs = millis();
  networkShutdownAtMs = 0;
  if (!setupApActive || WiFi.status() != WL_CONNECTED) startNetworkStack();
  Serial.println("NTP: sync requested");
}

void serviceInternetTime(unsigned long now) {
  if (ntpSyncPending) {
    if ((uint32_t)(now - ntpSyncStartedMs) > NTP_SYNC_TIMEOUT_MS) {
      Serial.println("NTP: sync timed out");
      ntpFailed = true;
      ntpFailedMs = now;
      ntpSyncPending = false;
      scheduleNetworkShutdown();
      return;
    }
    if (WiFi.status() == WL_CONNECTED && !ntpConfigured) {
      String timezone = clockTimezoneRule();
      configTzTime(timezone.c_str(), "pool.ntp.org", "time.google.com");
      ntpConfigured = true;
    }
    time_t epoch = time(nullptr);
    if (ntpConfigured && epoch > 1700000000 &&
        esp_sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
      tm local = {};
      localtime_r(&epoch, &local);
      lastNtpSyncYDay = local.tm_yday;
      ntpFailed = false;
      ntpSyncPending = false;
      setWallClockTrusted(true, "NTP");
      serviceWallClockSteps();
      serviceBatteryHistory(now, true);
      scheduleNetworkShutdown();
      Serial.println("NTP: time updated");
    }
    return;
  }

  if (!clockUseInternetTime) return;
  time_t epoch = time(nullptr);
  if (epoch < 1700000000) return;
  tm local = {};
  localtime_r(&epoch, &local);
  if (ntpFailed && (uint32_t)(now - ntpFailedMs) < NTP_RETRY_MS) return;
  if (local.tm_hour == 3 && local.tm_yday != lastNtpSyncYDay) {
    requestInternetTimeSync();
  }
}
