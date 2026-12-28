#pragma once

#include <Arduino.h>
#include <SD.h>
#include <unistd.h>

#include "hardware/i2c_bus.h"
#include "ui/backup_progress.h"

// Feeds ArduinoJson from an SD file through a small RAM buffer, yielding as it
// goes. deserializeJson(doc, file) reads one byte at a time and never yields,
// which is what starved the idle task and rebooted the remote before
// readSdFileToPsramBuffer() was introduced; this keeps the large yielded reads
// that fixed it without needing a buffer the size of the whole file.
class BufferedSdJsonStream : public Stream {
 public:
  explicit BufferedSdJsonStream(File &file) : file_(file) {}
  int available() override { return (int)(fill_ - pos_) + (int)file_.available(); }
  int read() override {
    if (pos_ >= fill_ && !refill()) return -1;
    consumed_++;
    return buffer_[pos_++];
  }
  int peek() override {
    if (pos_ >= fill_ && !refill()) return -1;
    return buffer_[pos_];
  }
  size_t readBytes(char *destination, size_t length) override {
    size_t moved = 0;
    while (moved < length) {
      if (pos_ >= fill_ && !refill()) break;
      size_t take = min(length - moved, fill_ - pos_);
      memcpy(destination + moved, buffer_ + pos_, take);
      pos_ += take;
      moved += take;
    }
    consumed_ += moved;
    return moved;
  }
  size_t write(uint8_t) override { return 0; }
  void flush() override {}
  size_t consumed() const { return consumed_; }
  // Drives the LCD bar from the bytes handed to the parser, across [low..high].
  void reportProgress(size_t total, float low, float high) {
    progressTotal_ = total;
    progressLow_ = low;
    progressHigh_ = high;
  }

 private:
  bool refill() {
    int got = file_.read(buffer_, sizeof(buffer_));
    if (got <= 0) {
      pos_ = fill_ = 0;
      return false;
    }
    fill_ = (size_t)got;
    pos_ = 0;
    // One yield per 16 KB read rather than per buffer: enough to keep the idle
    // task and the watchdog fed through a multi-megabyte parse without adding
    // a tick of latency to every kilobyte.
    if (++refills_ % 16 == 0) {
      vTaskDelay(1);
      if (progressTotal_) {
        setLcdBackupPhaseFraction("Reading backup",
          (float)consumed_ / (float)progressTotal_, progressLow_, progressHigh_);
      }
    }
    return true;
  }
  File &file_;
  uint8_t buffer_[1024];
  size_t fill_ = 0;
  size_t pos_ = 0;
  size_t consumed_ = 0;
  uint32_t refills_ = 0;
  size_t progressTotal_ = 0;
  float progressLow_ = 0.0f;
  float progressHigh_ = 1.0f;
};
