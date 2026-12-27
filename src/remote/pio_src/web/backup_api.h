#pragma once

#include <Arduino.h>

extern String backupUploadPath;
extern bool backupUploadOk;

void handleBackupList();
void handleBackupDownload();
void handleBackupDelete();
void handleBackupUploadData();
void handleBackupCreateApi();
void handleBackupProgressApi();
void handleBackupRestoreApi();
