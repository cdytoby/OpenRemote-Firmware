#include "web/chunk_upload.h"

#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include "model/runtime_config.h"
#include "storage/sd_card.h"
#include "web/chunk_writer.h"

volatile bool chunkUploadSessionActive = false;

// Whether this transfer turned Wi-Fi power save off, so it can be put back
// exactly as it was rather than left off for the rest of the session.
bool chunkUploadRadioBoosted = false;

// Resumable chunked upload session. One at a time is enough - WebConfig only
// ever transfers one large payload at once - and keeping a single session
// avoids any bookkeeping about concurrent writers to the same temp file.
String chunkUploadTarget;
String chunkUploadTempPath;
int chunkUploadFd = -1;
bool chunkUploadWriting = false;
unsigned long chunkUploadLastActivityMs = 0;
size_t chunkUploadBytes = 0;
uint32_t chunkUploadCrc = 0;

// The confirmed state as it stood before the chunk now being received. A chunk
// that only partly lands is repaired from here, so recovery re-reads at most
// one chunk instead of the whole file - see the mismatch branch.
uint32_t chunkUploadCrcAtChunkStart = 0;

ChunkUploadTiming chunkTiming = {};
unsigned long chunkTimingPrevEndMs = 0;
unsigned long chunkTimingStartMs = 0;
unsigned long chunkTimingFirstFeedMs = 0;
unsigned long chunkTimingLastFeedMs = 0;

void reportChunkTiming() {
  if (!chunkTiming.chunks) return;
  uint32_t n = chunkTiming.chunks;
  uint32_t totalMs = chunkTiming.idleMs + chunkTiming.recvMs +
                     chunkTiming.drainMs + chunkTiming.syncMs;
  uint32_t kbps = totalMs ? (uint32_t)((uint64_t)chunkTiming.bytes * 1000ULL / totalMs / 1024ULL) : 0;
  Serial.printf("Chunk timing over %lu chunks (%lu KB): idle %lums  recv %lums  "
                "drain %lums  sync %lums  = %lums/chunk, %lu KB/s\n",
                (unsigned long)n, (unsigned long)(chunkTiming.bytes / 1024),
                (unsigned long)(chunkTiming.idleMs / n),
                (unsigned long)(chunkTiming.recvMs / n),
                (unsigned long)(chunkTiming.drainMs / n),
                (unsigned long)(chunkTiming.syncMs / n),
                (unsigned long)(totalMs / n), (unsigned long)kbps);
  chunkTiming = {};
}

/*
  Incremental read-back verification.

  Checking a finished upload means reading the whole file off the card again
  and checksumming it, because the running CRC only proves the bytes arrived -
  not that the card stored them. On a 120MB database that took 112 seconds,
  all of it after the progress bar had reached 100% and none of it visible to
  anyone: one HTTP request went quiet for nearly two minutes and then said
  "installed".

  So it is done a slice at a time instead, one short request each, and the
  client draws a real progress bar from the answers. The file handle stays open
  across the slices deliberately - reopening and seeking to the next offset
  would walk the FAT cluster chain from the start every time, which is the same
  O(n^2) trap that made uploads themselves crawl before 4.86.
*/
String chunkVerifyTarget;
File chunkVerifyFile;
size_t chunkVerifyOffset = 0;
size_t chunkVerifyTotal = 0;
uint32_t chunkVerifyCrc = 0;
size_t chunkUploadBytesAtChunkStart = 0;
bool chunkUploadChunkOk = false;
String chunkUploadError;

// ---------------------------------------------------------------------------
// Resumable chunked upload
//
// A single multi-megabyte POST over the remote's SoftAP is fragile: any drop
// anywhere in the transfer loses the whole thing, which is why syncing a full
// configuration or installing WebConfig could need several attempts.
// These endpoints let WebConfig send the same payload as a sequence of small
// POSTs appended to one temp file, so a dropped connection costs one chunk
// rather than the entire upload, and the client can resume where the remote
// actually got to instead of starting again.
//
//   POST /api/upload/begin?target=T   - start (or restart) a session
//   GET  /api/upload/status?target=T  - bytes the remote currently holds
//   POST /api/upload/chunk?target=T&offset=N - append one chunk
//   POST /api/upload/finish?target=T  - validate and commit
//
// The commit step for each target is deliberately the same code the old
// single-shot endpoints used, so both paths behave identically once the bytes
// have landed.
// ---------------------------------------------------------------------------
String chunkUploadTempPathFor(const String &target) {
  if (target == "config") return String(RUNTIME_CONFIG_UPLOAD_PATH);
  if (target == "webconfig") return String("/tmp/index.upload.html");
  // The infrared database, which is the largest thing this remote ever
  // receives - over 200MB with its embedded index. Staged under /tmp and moved
  // into place only once the size and checksum agree, so a transfer that dies
  // part way leaves the previous database intact rather than a stump that
  // reports itself as installed.
  if (target == "irdb") {
    if (sdReady && !SD.exists("/irdb")) SD.mkdir("/irdb");
    return String("/tmp/OpenRemote.upload.irdb");
  }
  return String();
}

/*
  Holds the Wi-Fi radio awake for the duration of a transfer.

  A station defaults to WIFI_PS_MIN_MODEM, which duty-cycles the radio between
  beacons - fine for a remote that sends an occasional command, and ruinous for
  sustained throughput.

  Restored on close rather than left off, because the default is right for
  everything else the remote does.
*/
void setChunkUploadRadioBoost(bool on) {
  if (on == chunkUploadRadioBoosted) return;
  chunkUploadRadioBoosted = on;
  if (on) {
    WiFi.setSleep(false);
    esp_wifi_set_ps(WIFI_PS_NONE);
    Serial.println("Chunked upload: Wi-Fi power save off for the transfer");
  } else {
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    Serial.println("Chunked upload: Wi-Fi power save restored");
  }
}

void resetChunkUploadVerify() {
  if (chunkVerifyFile) chunkVerifyFile.close();
  chunkVerifyTarget = "";
  chunkVerifyOffset = 0;
  chunkVerifyTotal = 0;
  chunkVerifyCrc = 0;
}

void closeChunkUploadSession() {
  setChunkUploadRadioBoost(false);
  resetChunkUploadVerify();
  // Before the descriptor goes: the writer task holds it too.
  stopChunkWriter();
  if (chunkUploadFd >= 0) ::close(chunkUploadFd);
  chunkUploadFd = -1;
  chunkUploadWriting = false;
  chunkUploadTarget = "";
  chunkUploadTempPath = "";
  chunkUploadBytes = 0;
  chunkUploadCrc = 0;
  chunkUploadSessionActive = false;
}

void failChunkUploadIo(const char *operation, int error, size_t requested,
                       size_t accepted) {
  if (!error) error = EIO;
  Serial.printf("Chunked upload: SD %s failed errno=%d (%s) offset=%u "
                "requested=%u accepted=%u confirmed=%u heap=%u\n",
                operation, error, strerror(error), (unsigned)chunkUploadBytes,
                (unsigned)requested, (unsigned)accepted,
                (unsigned)chunkUploadBytesAtChunkStart,
                (unsigned)ESP.getFreeHeap());
  chunkUploadError = error == ENOSPC
    ? "The SD card is full. Free space and try again."
    : String("SD ") + operation + " failed (" + String(error) + ": " +
        strerror(error) + "). The last complete chunk has been preserved.";
  chunkUploadChunkOk = false;
}

void rollbackChunkUpload() {
  if (!chunkUploadWriting) return;
  // Nothing may still be in flight towards a file about to be truncated.
  drainChunkWriter();
  if (chunkUploadFd >= 0) ::close(chunkUploadFd);
  chunkUploadFd = -1;
  // Only complete, successfully synced chunks are acknowledged. An aborted
  // multipart request or failed disk write rolls back both offset and CRC.
  // The next request reopens WITHOUT append and removes the unconfirmed tail.
  chunkUploadBytes = chunkUploadBytesAtChunkStart;
  chunkUploadCrc = chunkUploadCrcAtChunkStart;
  chunkUploadWriting = false;
}

bool openChunkUploadFile() {
  if (chunkUploadFd >= 0) return true;
  String path = String("/sd") + chunkUploadTempPath;
  errno = 0;
  chunkUploadFd = ::open(path.c_str(), O_WRONLY | O_CREAT, 0666);
  if (chunkUploadFd < 0) {
    failChunkUploadIo("open", errno);
    return false;
  }
  // This is used at the start or after a failed/aborted chunk, never on the
  // healthy path. Explicit offsets make retrying safe even if a short write
  // had already changed the file. No stdio buffer or O_APPEND seek is involved.
  struct stat info;
  if (::fstat(chunkUploadFd, &info) != 0 || info.st_size < (off_t)chunkUploadBytes ||
      ::ftruncate(chunkUploadFd, (off_t)chunkUploadBytes) != 0 ||
      ::lseek(chunkUploadFd, (off_t)chunkUploadBytes, SEEK_SET) !=
        (off_t)chunkUploadBytes) {
    failChunkUploadIo("resume", errno);
    ::close(chunkUploadFd);
    chunkUploadFd = -1;
    return false;
  }
  Serial.printf("Chunked upload: sequential SD writer opened at %u for %s\n",
                (unsigned)chunkUploadBytes, chunkUploadTarget.c_str());
  return true;
}
