#pragma once

#include <Arduino.h>

extern volatile bool backupRequestPending;
extern volatile bool backupRequestRunning;
extern volatile bool restoreRequestPending;
extern volatile bool restoreNeedsRestart;
extern char restoreRequestName[64];
extern char backupRequestName[64];
extern const char *backupRequestOrigin;
extern char backupRequestError[128];
extern bool restoreReloadRestartsSleepTimer;

bool sdBusyWithBackupJob();
void serviceQueuedBackup();
