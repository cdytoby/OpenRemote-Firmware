#include "backup/embedded_files.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <mbedtls/base64.h>

#include "backup/backup_files.h"
#include "storage/sd_files.h"
#include "ui/backup_progress.h"

// A full backup previously only ever recorded a *path* to a sibling
// "_assets" folder on the same SD card (nativeAssets) - restoring it on a
// different remote, or the same remote with a fresh SD card, silently
// dropped every custom icon and theme wallpaper, since that folder simply
// doesn't exist there. These two functions instead embed the actual file
// bytes (base64) directly in the backup JSON, so a copy saved to a computer
// is fully self-contained. Recurses like copySdTree()/countSdFiles(), since
// icons/themes can have subfolders.
//
// False if a file could not be read, so that the backup would miss it.
bool embedSdFilesAsBase64(JsonArray target, const String &directory) {
  if (isBackupExcludedPath(directory)) {
    Serial.printf("Backup: refusing to embed %s - excluded from backups\n",
                  directory.c_str());
    return true;
  }
  File root = SD.open(directory);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return true;
  }
  bool complete = true;
  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    String path = entry.path();
    bool isDirectory = entry.isDirectory();
    if (isDirectory) {
      entry.close();
      complete = embedSdFilesAsBase64(target, path) && complete;
      continue;
    }
    if (entry.size() == 0) {   // nothing to save
      entry.close();
      continue;
    }
    size_t rawSize = 0;
    uint8_t *raw = readSdFileToPsramBuffer(entry, rawSize);
    entry.close();
    // One per file. This runs on the Arduino loop for an LCD backup but on the
    // HTTP worker for /api/backups/create, and a full backup is tens of files
    // and several megabytes of reading and base64 - the same shape that let the
    // task watchdog abort the restore before 5.15.
    vTaskDelay(1);
    if (!raw) {
      Serial.printf("Backup: could not read %s\n", path.c_str());
      complete = false;
      continue;
    }
    size_t encodedLen = 0;
    mbedtls_base64_encode(nullptr, 0, &encodedLen, raw, rawSize);
    uint8_t *encoded = static_cast<uint8_t *>(ps_malloc(encodedLen + 1));
    if (!encoded) {
      Serial.printf("Backup: not enough memory for %s\n", path.c_str());
      complete = false;
      free(raw);
      continue;
    }
    size_t actualLen = 0;
    int rc = mbedtls_base64_encode(encoded, encodedLen, &actualLen, raw, rawSize);
    free(raw);
    if (rc != 0) {
      complete = false;
      free(encoded);
      continue;
    }
    encoded[actualLen] = '\0';
    JsonObject fileEntry = target.add<JsonObject>();
    fileEntry["path"] = path;
    fileEntry["data"] = reinterpret_cast<const char *>(encoded);
    free(encoded);
    advanceLcdBackupProgress();
  }
  root.close();
  return complete;
}

// The base64 payload of one embedded-files array, in bytes. Shares the
// restore's progress bar between arrays by how much work each really is: one
// expanded wallpaper outweighs every icon in the backup put together.
size_t embeddedFilesBytes(JsonArrayConst files) {
  size_t total = 0;
  for (JsonObjectConst fileEntry : files) {
    const char *data = fileEntry["data"] | "";
    if (!data[0]) data = fileEntry["src"] | "";
    total += strlen(data);
  }
  return total;
}

// Reports across [bandLow..bandHigh] of the one restore bar, never 0-100% of
// its own. A full backup calls this four times - icons, theme assets, widget
// wallpapers, device files - and each call used to restart the bar from zero.
bool restoreEmbeddedFiles(JsonArrayConst files, String &error,
                          float bandLow, float bandHigh) {
  const size_t totalBytes = embeddedFilesBytes(files);
  size_t doneBytes = 0;
  auto reportRestoreProgress = [&](size_t extra) {
    float within = totalBytes ? (float)(doneBytes + extra) / (float)totalBytes : 1.0f;
    setLcdBackupPhaseFraction("Restoring files", within, bandLow, bandHigh);
  };
  reportRestoreProgress(0);
  /*
    One scratch buffer for the whole call, on the heap.

    It was a plain local array, which put 3 KB on the stack of whichever task
    was running - and this runs on the HTTP worker, already deep inside
    ArduinoJson and the web server. That overflowed it: 5.16 failed every
    restore with "Could not restore <some theme file>", a short write from a
    File object sitting in smashed stack memory, which read as an SD fault and
    is not one.
  */
  const size_t B64_BLOCK = 4096;                     // a multiple of 4
  const size_t B64_DECODED = (B64_BLOCK / 4) * 3;
  uint8_t *decodeBuffer = static_cast<uint8_t *>(malloc(B64_DECODED));
  if (!decodeBuffer) {
    error = "Out of memory restoring backed-up icons/themes";
    return false;
  }
  uint32_t blockCount = 0;
  for (JsonObjectConst fileEntry : files) {
    const char *path = fileEntry["path"] | "";
    const char *data = fileEntry["data"] | "";
    // WebConfig embeds custom icons as a full data: URL in "src" rather than
    // the bare base64 in "data" that the firmware's own backups use. Only the
    // latter was recognised, so every icon entry fell through the !data[0]
    // check below and custom icons were silently never written back - from a
    // full backup as well as from an icons export. Accept both shapes and
    // skip past the "data:image/png;base64," prefix.
    if (!data[0]) {
      const char *src = fileEntry["src"] | "";
      const char *comma = strchr(src, ',');
      if (comma && strncmp(src, "data:", 5) == 0) data = comma + 1;
    }
    if (!path[0] || !data[0]) continue;
    size_t dataLen = strlen(data);
    /*
      Retried from the top, with a fresh handle, because a short write here is
      not a bad card.

      Nothing locks the SD between the HTTP worker and the Arduino loop, and
      every yield in the write loop below is a window for the loop to read the
      very files being written - which is why the failures land on
      /themes/*.rgb565, the ones the LCD renders from. A restore over HTTP
      failed perhaps two times in five that way, always on a theme, while the
      same backup restored from the LCD menu never did: that path runs ON the
      Arduino loop, so there is no second user of the card.

      Once a write fails FatFs latches the error on the file object and every
      later write to it fails too - ABORT() sets fp->err, f_write checks it,
      and only f_open clears it (see the note on reopenChunkWriteFd()). So the
      handle is closed and the file started again rather than resumed.
    */
    bool ok = false;
    for (uint8_t attempt = 0; attempt < 3 && !ok; attempt++) {
      if (attempt) {
        Serial.printf("Restore: retrying %s (attempt %u)\n", path, attempt + 1);
        vTaskDelay(pdMS_TO_TICKS(40));
      }
    SD.remove(path);
    File out = SD.open(path, FILE_WRITE);
    /*
      Decoded and written a block at a time, never allocated whole.

      This used to ps_malloc() the entire decoded asset - up to nearly 2 MB of
      *contiguous* PSRAM for one expanded wallpaper - and a full backup is
      around 65 such files. That succeeds on a clean heap and fails once PSRAM
      is fragmented, which it always is with the web server up, so restoring
      from WebConfig failed where the same file restored from the LCD menu
      worked. It was intermittent in the worst way: the same backup, restored
      twice in a row, went "ok" then "Out of memory restoring backed-up
      icons/themes".

      Base64 is a fixed 4:3 encoding and these strings carry no whitespace, so
      any block of input whose length is a multiple of 4 decodes standalone.
      Padding can only appear in the final block. That caps the working set at
      3 KB however large the asset is, and the yield per block keeps the task
      watchdog fed - a full backup is minutes of decoding and SD writing on one
      HTTP worker, which used to abort the firmware outright.
    */
    ok = (bool)out;
    size_t offset = 0;
    while (ok && offset < dataLen) {
      size_t take = min(B64_BLOCK, dataLen - offset);
      size_t produced = 0;
      int rc = mbedtls_base64_decode(decodeBuffer, B64_DECODED, &produced,
                                     reinterpret_cast<const unsigned char *>(data + offset),
                                     take);
      if (rc != 0) {
        if (out) out.close();
        free(decodeBuffer);
        error = String("Corrupt embedded asset data for ") + path;
        return false;
      }
      if (produced && out.write(decodeBuffer, produced) != produced) ok = false;
      offset += take;
      // Every 8th block - 24 KB written - rather than every one. The watchdog
      // only needs feeding a few times a second, and each yield is a window
      // for the Arduino loop to touch the same SD card with no lock between
      // them, so they are kept as sparse as the timeout allows.
      if ((++blockCount & 7) == 0) vTaskDelay(1);
      // Within the file too: a 2 MB wallpaper is several seconds on its own.
      if ((blockCount & 15) == 0) reportRestoreProgress(offset);
    }
    if (out) out.close();
    }
    if (!ok) {
      free(decodeBuffer);
      error = String("Could not restore ") + path + " after 3 attempts";
      return false;
    }
    doneBytes += dataLen;
    reportRestoreProgress(0);
  }
  free(decodeBuffer);
  return true;
}
