#pragma once

#include <Arduino.h>
#include <SD.h>

#include "irdb/irdb_v3_search.h"

/*
  Hands back one line at a time from a byte range of the open file, without
  copying it. The line is NUL-terminated in the buffer in place of its newline
  and stays valid until the next call. A line longer than IRDB_V3_MAX_LINE is
  malformed and skipped whole.
*/
struct IrdbLineReader {
  File *file = nullptr;
  uint8_t *buffer = nullptr;
  size_t capacity = 0;
  size_t filled = 0;
  size_t cursor = 0;
  uint64_t remaining = 0;
  uint32_t blocks = 0;

  bool begin(File &f, uint8_t *buf, size_t cap, uint64_t from, uint64_t length) {
    file = &f;
    buffer = buf;
    capacity = cap;
    filled = cursor = 0;
    remaining = length;
    return f.seek((uint32_t)from);
  }

  bool refill() {
    if (cursor) {
      memmove(buffer, buffer + cursor, filled - cursor);
      filled -= cursor;
      cursor = 0;
    }
    if (!remaining || filled >= capacity) return false;
    size_t want = capacity - filled;
    if ((uint64_t)want > remaining) want = (size_t)remaining;
    int got = file->read(buffer + filled, want);
    if (got <= 0) { remaining = 0; return false; }
    filled += (size_t)got;
    remaining -= (uint64_t)got;
    blocks++;
    return true;
  }

  bool next(char *&line, size_t &length) {
    for (;;) {
      uint8_t *start = buffer + cursor;
      uint8_t *end = (uint8_t *)memchr(start, '\n', filled - cursor);
      if (end) {
        *end = 0;
        line = (char *)start;
        length = (size_t)(end - start);
        cursor = (size_t)(end - buffer) + 1;
        if (length > IRDB_V3_MAX_LINE) continue;
        return true;
      }
      if (filled - cursor >= capacity - 1) {
        // No newline in a full buffer: drop it and resynchronise.
        cursor = filled;
      }
      if (!refill()) {
        // A last line with no newline still counts.
        if (filled > cursor && filled < capacity) {
          buffer[filled] = 0;
          line = (char *)(buffer + cursor);
          length = filled - cursor;
          cursor = filled;
          return length <= IRDB_V3_MAX_LINE;
        }
        return false;
      }
    }
  }
};
