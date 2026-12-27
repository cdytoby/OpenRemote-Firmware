#include "web/web_transfer.h"

#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include <fcntl.h>
#include <unistd.h>

#include "web/chunk_upload.h"
#include "web/web_server.h"

volatile bool webConfigTransferActive = false;

bool webConfigTransferBusy() {
  return webConfigTransferActive || chunkUploadSessionActive;
}

volatile bool webConfigTransferCancelRequested = false;

void serviceUiDuringLongHttpTransfer() {
  // HTTP runs on core 0. LVGL, touch and keypad belong exclusively to the
  // Arduino loop on core 1, so a long transfer only yields its worker here.
  vTaskDelay(1);
}

bool streamSdFileCooperatively(File &file, const char *mimeType) {
  if (!file) return false;
  const size_t total = file.size();
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.setContentLength(total);
  webServer.send(200, mimeType, "");

  WiFiClient client = webServer.client();
  client.setNoDelay(true);
  uint8_t buffer[1024];
  size_t sent = 0;
  unsigned long lastProgressMs = millis();
  while (!webConfigTransferCancelRequested && client.connected() && sent < total) {
    int readCount = file.read(buffer, min(sizeof(buffer), total - sent));
    if (readCount <= 0) break;
    size_t offset = 0;
    while (!webConfigTransferCancelRequested && client.connected() &&
           offset < (size_t)readCount) {
      size_t written = client.write(buffer + offset, (size_t)readCount - offset);
      if (written) {
        offset += written;
        sent += written;
        lastProgressMs = millis();
      }
      if (millis() - lastProgressMs > 15000UL) {
        Serial.println("HTTP stream: client stalled");
        client.stop();
        return false;
      }
      serviceUiDuringLongHttpTransfer();
    }
  }
  if (webConfigTransferCancelRequested) {
    Serial.println("HTTP stream: cancelled by LCD navigation");
    client.stop();
    return false;
  }
  Serial.printf("HTTP stream: %u/%u bytes sent\n", (unsigned)sent, (unsigned)total);
  return sent == total;
}

/*
  Writes one upload buffer to the SD card, surviving a transient card error.

  FatFs marks a file handle as failed on any disk error and refuses every later
  write until it is reopened - see the long note on reopenChunkWriteFd(). This
  card glitches roughly once every 800KB, so any upload past a megabyte or two
  was a coin toss: the identical 3MB backup succeeded once and then failed twice
  in a row, which is exactly what "Backup upload failed" was. Saving to a
  computer worked because that path never touches the card at all.

  Every multipart upload handler had the same single unguarded write and the
  same coin toss - backups, device files, WebConfig, the IR database, icons,
  themes, wallpapers - so they all call this now.

  `confirmed` is the byte count the card is known to hold, which for a
  multipart upload is upload.totalSize: WebServer adds currentSize to it only
  AFTER this handler returns (Parsing.cpp:362), so during the call it is
  precisely the total before this buffer. The recovery truncates back to that
  and reopens for append, because reopening with FILE_WRITE would empty the
  file and FatFs will not write through the failed handle again.
*/
bool writeUploadChunkToSd(File &file, size_t confirmed,
                          const uint8_t *data, size_t length) {
  for (uint8_t attempt = 0; attempt < 6; attempt++) {
    if (file && file.write(data, length) == length) return true;
    if (!file) return false;
    // Asked of the file rather than passed in. Every caller stages to a
    // different path and naming them by hand got four of seven wrong on the
    // first attempt - a mistake that would have truncated an unrelated file.
    String path = file.path();
    file.close();
    if (!path.length()) return false;
    delay(5);
    String posixPath = String("/sd") + path;
    int fd = ::open(posixPath.c_str(), O_WRONLY);
    if (fd >= 0) {
      ::ftruncate(fd, (off_t)confirmed);
      ::close(fd);
    }
    file = SD.open(path, FILE_APPEND);
    if (!file) return false;
    Serial.printf("SD upload: card glitched at %u in %s, handle reopened\n",
                  (unsigned)confirmed, path.c_str());
  }
  return false;
}
