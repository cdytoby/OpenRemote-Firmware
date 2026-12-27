#include "storage/sd_files.h"

#include <Arduino.h>
#include <SD.h>

// ArduinoJson reads a File one byte at a time while scanning string values
// (see ArduinoStreamReader::read()), and neither that nor deserializeJson()
// itself ever yields. A runtime.json with embedded base64 image data is large
// enough that this can run for several seconds straight, starving the idle
// task on whichever core called it and tripping the task watchdog outright -
// confirmed by a live crash (task_wdt abort inside JsonDeserializer::
// skipQuotedString, reached from deserializeJson(doc, file) in
// handleRuntimeConfigDownload). Reading the whole file into a PSRAM buffer
// first is a few large, yielded SD reads instead of thousands of tiny ones,
// and parsing JSON from RAM afterwards is fast enough to need no yielding of
// its own. Caller must free() the returned buffer. Returns nullptr on any
// read failure or if the file is empty.
uint8_t *readSdFileToPsramBuffer(File &file, size_t &outSize) {
  outSize = 0;
  const size_t total = file.size();
  if (!file || total == 0) return nullptr;
  uint8_t *buffer = static_cast<uint8_t *>(
    psramFound() ? ps_malloc(total + 1) : malloc(total + 1));
  if (!buffer) return nullptr;
  size_t read = 0;
  while (read < total) {
    int chunk = file.read(buffer + read, min((size_t)4096, total - read));
    if (chunk <= 0) {
      free(buffer);
      return nullptr;
    }
    read += (size_t)chunk;
    vTaskDelay(1);
  }
  buffer[total] = '\0';
  outSize = total;
  return buffer;
}
