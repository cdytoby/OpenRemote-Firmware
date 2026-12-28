#pragma once

#include <Arduino.h>
#include <SD.h>

uint8_t *readSdFileToPsramBuffer(File &file, size_t &outSize);
