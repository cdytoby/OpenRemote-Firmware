#pragma once

#include <Arduino.h>
#include <SD.h>

// Reads one newline-terminated line from an open file without running past a
// section boundary. The embedded sections are followed immediately by more
// data, so readStringUntil('\n') alone would happily read into the next one.
/*
  Reads the embedded index one line at a time, in blocks.

  This used to call file.read() for every single byte. The search section of a
  14,551 device database is 2.87MB, so one search meant three million separate
  trips through the filesystem - and a search that looked like it never
  finished at all, which is exactly how it was reported. Both the search and
  the per-device lookup scan this same section, so both were affected.

  Reading it in 64KB blocks and cutting the lines in memory is the identical
  scan in forty-five reads instead of three million. The buffer is one byte
  longer than it is ever filled, so a line can be terminated in place and
  handed to String without copying it a character at a time.
*/
struct IrdbIndexScanner {
  File file;
  uint8_t *buffer = nullptr;
  size_t capacity = 0;
  size_t filled = 0;
  size_t cursor = 0;
  uint64_t remaining = 0;

  bool begin(const String &path, uint64_t from, uint64_t length) {
    file = SD.open(path, FILE_READ);
    if (!file) return false;
    if (from && !file.seek((uint32_t)from)) { file.close(); return false; }
    capacity = 64 * 1024;
    buffer = (uint8_t *)ps_malloc(capacity + 1);
    if (!buffer) {
      capacity = 4096;
      buffer = (uint8_t *)malloc(capacity + 1);
    }
    if (!buffer) { file.close(); return false; }
    remaining = length;
    return true;
  }

  void end() {
    if (buffer) { free(buffer); buffer = nullptr; }
    if (file) file.close();
  }

  bool nextLine(String &line) {
    line = "";
    for (;;) {
      if (cursor >= filled) {
        if (!remaining) return line.length() > 0;
        size_t want = capacity;
        if ((uint64_t)want > remaining) want = (size_t)remaining;
        int got = file.read(buffer, want);
        if (got <= 0) return line.length() > 0;
        filled = (size_t)got;
        cursor = 0;
        remaining -= (uint64_t)got;
      }
      size_t start = cursor;
      while (cursor < filled && buffer[cursor] != '\n') cursor++;
      size_t run = cursor - start;
      if (run && line.length() < 2048) {
        if (line.length() + run > 2048) run = 2048 - line.length();
        // Terminate in place. buffer[cursor] is either the newline about to be
        // skipped or the spare byte past the fill, so nothing is lost.
        uint8_t saved = buffer[start + run];
        buffer[start + run] = 0;
        line += (const char *)(buffer + start);
        buffer[start + run] = saved;
      }
      if (cursor < filled) { cursor++; return true; }
    }
  }
};
