#pragma once

#include <Arduino.h>

bool fileCrc32(const String &path, uint32_t &crcOut, size_t &bytesOut);
uint32_t crc32Update(uint32_t crc, const uint8_t *data, size_t length);
