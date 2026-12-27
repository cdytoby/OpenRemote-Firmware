#pragma once

#include <Arduino.h>
#include <unistd.h>

#include "ui/backup_progress.h"

/*
  Counts bytes on their way to the card so the write can report progress.

  serializeJsonPretty() offers no progress of its own and is the longest step
  of a backup; measureJsonPretty() gives the exact size beforehand, so counting
  what passes through turns that silence into a real percentage.
*/
struct BackupProgressWriter : public Print {
  Print &target;
  size_t total;
  size_t done = 0;
  size_t sinceReport = 0;
  BackupProgressWriter(Print &t, size_t bytes) : target(t), total(bytes) {}
  void note(size_t bytes) {
    done += bytes;
    sinceReport += bytes;
    // Redrawing per byte would cost far more than the write itself. 32KB is
    // roughly one percent of a typical backup.
    if (sinceReport >= 32768 && total) {
      sinceReport = 0;
      setLcdBackupPhaseFraction("Writing backup", (float)done / (float)total, 0.70f, 1.0f);
      /*
        Serialising a backup is minutes of solid work and offers no natural
        break. On the Arduino loop that is merely slow; on the HTTP worker,
        which is where /api/backups/create runs it, nothing resets the task
        watchdog and the firmware is aborted part-way - the same failure that
        killed the restore before 5.15. This 32 KB checkpoint already exists
        for the progress bar, so the yield rides along with it.
      */
      vTaskDelay(1);
    }
  }
  size_t write(uint8_t b) override {
    size_t n = target.write(b);
    note(n);
    return n;
  }
  size_t write(const uint8_t *buffer, size_t size) override {
    size_t n = target.write(buffer, size);
    note(n);
    return n;
  }
};
