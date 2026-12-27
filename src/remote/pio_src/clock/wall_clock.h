#pragma once

#include <Arduino.h>

static const char *const OPENREMOTE_TZ = "AEST-10AEDT,M10.1.0,M4.1.0/3";

extern bool rtcWallClockTrusted;
extern bool wallClockTrusted;
extern bool scheduledNtpWake;
extern bool ntpSyncPending;
extern unsigned long ntpSyncStartedMs;

time_t defaultClockSeedEpoch();
void applyClockMode(bool userSetTime = false);
void requestInternetTimeSync();
void serviceInternetTime(unsigned long now);
