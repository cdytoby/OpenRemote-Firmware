#include "storage/crc32.h"

#include <Arduino.h>
#include <SD.h>

#include "hardware/i2c_bus.h"

/*
  Checksums part of a file, yielding as it goes.

  The unyielded version of this is what actually crashed a 200MB upload. It ran
  on the HTTP task whenever a chunk mismatched, read the WHOLE file in 512 byte
  bites, and never gave the scheduler a turn - so the time it held core 0 grew
  with the file. At roughly 7.8MB it finally exceeded the five second task
  watchdog and the remote aborted with IDLE0 starved. The crash point did not
  move when an unrelated O(n^2) file-open was fixed, which is what identified
  this as the real cause: the threshold tracks file SIZE, not chunk count.

  4KB reads rather than 512B, because eight times fewer SD transactions for the
  same bytes, and a vTaskDelay every 64KB so the idle task always gets a turn no
  matter how large the range is.
*/
static bool fileCrc32Range(const String &path, size_t from, size_t to,
                           uint32_t &crcInOut, size_t &bytesOut) {
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  if (from && !file.seek((uint32_t)from)) { file.close(); return false; }
  // 64KB a time, from PSRAM. This used to read 4KB, which for a 120MB database
  // is thirty thousand trips through FATFS and took 112 seconds - a quarter of
  // the entire transfer, spent after the progress bar had already reached 100%.
  // The falllback keeps a board without PSRAM working at the old size.
  size_t readBytes = 64 * 1024;
  static const size_t YIELD_EVERY = 64 * 1024;
  uint8_t *buffer = (uint8_t *)ps_malloc(readBytes);
  if (!buffer) {
    readBytes = 4096;
    buffer = (uint8_t *)malloc(readBytes);
  }
  if (!buffer) { file.close(); return false; }
  size_t total = from;
  size_t sinceYield = 0;
  while (total < to) {
    size_t want = to - total;
    if (want > readBytes) want = readBytes;
    int got = file.read(buffer, want);
    if (got <= 0) break;
    crcInOut = crc32Update(crcInOut, buffer, (size_t)got);
    total += (size_t)got;
    sinceYield += (size_t)got;
    if (sinceYield >= YIELD_EVERY) {
      sinceYield = 0;
      vTaskDelay(1);
    }
  }
  free(buffer);
  file.close();
  bytesOut = total;
  return true;
}

// CRC32 and length of a file as it exists on the card, so what was written can
// be compared with what was meant to be written.
bool fileCrc32(const String &path, uint32_t &crcOut, size_t &bytesOut) {
  File probe = SD.open(path, FILE_READ);
  if (!probe) return false;
  size_t size = (size_t)probe.size();
  probe.close();
  crcOut = 0;
  return fileCrc32Range(path, 0, size, crcOut, bytesOut);
}

// Plain CRC-32 (same polynomial as zip/PNG), accumulated as chunks arrive so
// verifying an upload costs no extra pass over the SD card.
uint32_t crc32Update(uint32_t crc, const uint8_t *data, size_t length) {
  crc = ~crc;
  while (length--) {
    crc ^= *data++;
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
    }
  }
  return ~crc;
}
