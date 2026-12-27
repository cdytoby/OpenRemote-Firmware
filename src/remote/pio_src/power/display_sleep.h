#pragma once

#include <Arduino.h>

extern bool displaySleeping;
extern unsigned long lastWakeMs;
extern unsigned long displaySleepStartedMs;
extern unsigned long nextDeepSleepAttemptMs;
extern int16_t sleepBaseX;
extern int16_t sleepBaseY;
extern int16_t sleepBaseZ;
extern unsigned long faceDownSinceMs;

void serviceFaceDownSleep(unsigned long now);
void captureSleepBaseline();
void enterDisplaySleep();
void wakeDisplay();
