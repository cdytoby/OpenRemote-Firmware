#pragma once

#include <Arduino.h>
#include <SD.h>

extern volatile bool webConfigTransferActive;
extern volatile bool webConfigTransferCancelRequested;

bool webConfigTransferBusy();
void serviceUiDuringLongHttpTransfer();
bool streamSdFileCooperatively(File &file, const char *mimeType);
bool writeUploadChunkToSd(File &file, size_t confirmed,
                          const uint8_t *data, size_t length);
