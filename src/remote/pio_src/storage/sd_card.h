#pragma once

#include <Arduino.h>
#include <SPI.h>

extern bool sdReady;
extern char sdStatusText[64];
extern SPIClass sdSpi;
extern const char *sdFolders[];
extern const uint8_t SD_FOLDER_COUNT;

bool createSdFolderIfMissing(const char *path);
bool initSdStorage();
void clearStaleUploadStaging();
void diagnoseSdCardHealth();
