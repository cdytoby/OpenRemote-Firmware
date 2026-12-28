#include "storage/file_validation.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "storage/buffered_sd_json_stream.h"
#include "storage/psram_json_allocator.h"

// Confirms a JSON file on the card parses end to end, and says why when it
// does not.
//
// This used to call readSdFileToPsramBuffer() and parse the result into a full
// JsonDocument, which needs one *contiguous* PSRAM block the size of the file
// plus a document tree - about 1.4 MB for a full backup carrying embedded
// icons, themes and .ir files. ORUSB PING reports ~8 MB of PSRAM free, but
// that is the total; LVGL's draw buffers and the theme wallpapers leave the
// largest free *block* much smaller, and ps_malloc() fails on fragmentation
// well before the 4 MB upload cap. Either failure returned a bare false, which
// 2.90 reported as "did not arrive as complete JSON" - so a backup that had in
// fact arrived perfectly (Studio verifies every 1024-byte window is
// acknowledged at its exact offset, and the upload only finishes when the byte
// count matches exactly) was rejected as a truncated transfer, and the same
// parse is what failed later at restore for the backups that did get saved.
//
// Streaming the file through an empty filter costs a few kilobytes whatever
// the file size: the filter keeps nothing, so there is no tree, and the stream
// means there is no whole-file copy. Nothing here scales with the backup.
bool jsonFileParsesCompletely(const String &path, String &reason) {
  File file = SD.open(path, FILE_READ);
  if (!file) {
    reason = "the file could not be opened on the SD card";
    return false;
  }
  const size_t size = file.size();
  if (size == 0) {
    file.close();
    reason = "the file is empty";
    return false;
  }

  // Check the top level is an object directly rather than inferring it from
  // what an empty filter leaves behind for a non-object document.
  int firstByte = -1;
  while (file.available()) {
    int value = file.read();
    if (value < 0) break;
    if (value == ' ' || value == '\t' || value == '\r' || value == '\n') continue;
    firstByte = value;
    break;
  }
  if (firstByte != '{') {
    file.close();
    reason = "the file does not start a JSON object";
    return false;
  }
  if (!file.seek(0)) {
    file.close();
    reason = "the file could not be rewound for parsing";
    return false;
  }

  JsonDocument filter;
  filter.to<JsonObject>();  // empty object: check syntax, keep nothing
  JsonDocument doc(&psramJsonAllocator);
  BufferedSdJsonStream stream(file);
  const uint32_t startedMs = millis();
  DeserializationError parseError =
    deserializeJson(doc, stream, DeserializationOption::Filter(filter));
  const uint32_t elapsedMs = millis() - startedMs;
  const size_t consumed = stream.consumed();
  file.close();

  if (parseError) {
    reason = String(parseError.c_str()) + " at byte " + String((uint32_t)consumed) +
             " of " + String((uint32_t)size);
    Serial.printf("JSON validate: %s failed (%s) at %u of %u byte(s) in %u ms; "
                  "largest free PSRAM block %u\n",
                  path.c_str(), parseError.c_str(), (unsigned)consumed,
                  (unsigned)size, (unsigned)elapsedMs,
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    return false;
  }
  Serial.printf("JSON validate: %s parsed %u byte(s) in %u ms\n",
                path.c_str(), (unsigned)size, (unsigned)elapsedMs);
  reason = "";
  return true;
}

// A complete HTML document ends with </html>. Checking only the header (as
// uploadedWebConfigLooksValid() used to) cannot tell a whole file from one
// truncated at 90%, because the opening tags are all in the first few hundred
// bytes - which is how a partial upload was installed and left the browser
// rendering half the embedded remote image and then noise.
bool htmlFileLooksComplete(const String &path) {
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  size_t size = file.size();
  if (size < 1024) {
    file.close();
    return false;
  }
  size_t tailLength = size < 512 ? size : 512;
  if (!file.seek(size - tailLength)) {
    file.close();
    return false;
  }
  String tail;
  tail.reserve(tailLength + 1);
  while (file.available()) tail += (char)file.read();
  file.close();
  tail.toLowerCase();
  return tail.indexOf("</html>") >= 0;
}
