#include "web/chunk_upload_api.h"

#include <Arduino.h>
#include <SD.h>
#include <WebServer.h>
#include <unistd.h>
#include <errno.h>

#include "core/version.h"
#include "irdb/irdb_metadata.h"
#include "storage/crc32.h"
#include "storage/sd_card.h"
#include "web/chunk_upload.h"
#include "web/chunk_writer.h"
#include "web/runtime_config_api.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"
#include "web/webconfig_page.h"

void handleChunkUploadCancel() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (webServer.arg("target") == chunkUploadTarget) closeChunkUploadSession();
  sendJson(200, "{\"ok\":true}");
}

void handleChunkUploadBegin() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  String target = webServer.arg("target");
  String path = chunkUploadTempPathFor(target);
  if (!path.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Unknown upload target\"}");
    return;
  }
  closeChunkUploadSession();
  chunkUploadSessionActive = true;
  chunkUploadLastActivityMs = millis();
  setChunkUploadRadioBoost(true);
  SD.remove(path);
  chunkUploadTarget = target;
  chunkUploadTempPath = path;
  chunkUploadBytes = 0;
  chunkUploadCrc = 0;
  chunkUploadError = "";
  chunkUploadBytesAtChunkStart = 0;
  chunkUploadCrcAtChunkStart = 0;
  const uint64_t totalBytes = SD.totalBytes();
  const uint64_t usedBytes = SD.usedBytes();
  const uint64_t freeBytes = totalBytes > usedBytes ? totalBytes - usedBytes : 0;
  const size_t expectedBytes = strtoul(webServer.arg("size").c_str(), nullptr, 10);
  Serial.printf("Chunked upload: SD free=%llu total=%llu expected=%u\n",
                freeBytes, totalBytes, (unsigned)expectedBytes);
  if (expectedBytes && (uint64_t)expectedBytes > freeBytes) {
    closeChunkUploadSession();
    sendJson(507, "{\"ok\":false,\"error\":\"Not enough free space on the SD card for this upload\"}");
    return;
  }
  // A String assignment is a heap allocation. Under real memory pressure it
  // can fail and leave chunkUploadTarget empty rather than throw - which used
  // to surface many chunks later as "No upload session for this target" on
  // the very first chunk, with nothing to say why. Checked here so a genuine
  // low-memory condition is reported as exactly that, at the moment it
  // happens, instead of masquerading as a session bug several requests later.
  if (chunkUploadTarget != target) {
    closeChunkUploadSession();
    Serial.printf("Chunked upload: begin target=%s REFUSED - could not allocate "
                  "session state, heapFree=%u\n", target.c_str(), (unsigned)ESP.getFreeHeap());
    sendJson(503, "{\"ok\":false,\"error\":\"Not enough free memory to start this upload right now. "
                  "Wait a moment and try again.\"}");
    return;
  }
  Serial.printf("Chunked upload: begin target=%s heapFree=%u psramFree=%u\n",
                target.c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  // "raw" tells the client it may post chunks as bare octet-streams on
  // /api/upload/raw. It has to be advertised rather than discovered: probing
  // for the route would mean sending a whole chunk to firmware that might not
  // have it, and an unknown URI makes the web server try to buffer the entire
  // body in heap before answering 404.
  sendJson(200, "{\"ok\":true,\"bytes\":0,\"raw\":true,\"verify\":true}");
}

void handleChunkUploadStatus() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String target = webServer.arg("target");
  size_t bytes = (target.length() && target == chunkUploadTarget) ? chunkUploadBytes : 0;
  if (target == chunkUploadTarget) chunkUploadLastActivityMs = millis();
  sendJson(200, String("{\"ok\":true,\"bytes\":") + String((unsigned)bytes) + "}");
}

/*
  One chunk, four steps, two transports.

  A chunk arrives either as a multipart form part on /api/upload/chunk or as a
  bare body on /api/upload/raw. Only the framing differs, so everything below
  the framing lives here and both routes drive the same four calls: begin,
  feed, finish, abort.
*/
static void beginChunkUploadRequest(const String &target, size_t offset, bool authorized) {
  // A chunk whose connection simply died never reaches the abort callback, so
  // every chunk starts by settling whatever the last one left behind.
  drainChunkWriter();
  chunkFillUsed = 0;
  chunkWriteFailed = false;
  chunkWriteErrno = 0;
  rollbackChunkUpload();
  if (authorized && sdReady && target.length() && target != chunkUploadTarget &&
      offset == 0) {
    String path = chunkUploadTempPathFor(target);
    if (path.length()) {
      closeChunkUploadSession();
      chunkUploadSessionActive = true;
      SD.remove(path);
      chunkUploadTarget = target;
      chunkUploadTempPath = path;
    }
  }
  chunkUploadWriting = false;
  chunkUploadChunkOk = authorized && sdReady &&
                       target.length() && target == chunkUploadTarget;
  chunkUploadError = "";
  if (!chunkUploadChunkOk) {
    chunkUploadError = !authorized ? "Not authorized for this upload"
                     : !sdReady ? "SD card unavailable"
                     : !target.length() ? "Upload chunk carried no target"
                     : "No upload session for this target";
  } else if (offset != chunkUploadBytes) {
    chunkUploadChunkOk = false;
    chunkUploadError = "Chunk offset mismatch";
  } else {
    chunkUploadBytesAtChunkStart = chunkUploadBytes;
    chunkUploadCrcAtChunkStart = chunkUploadCrc;
    chunkUploadWriting = true;
    chunkUploadChunkOk = openChunkUploadFile() && startChunkWriter();
    if (chunkUploadChunkOk) chunkUploadChunkOk = takeChunkFillBuffer();
    if (!chunkUploadChunkOk && !chunkUploadError.length()) {
      chunkUploadError = "Could not start the SD writer";
    }
  }
  if (!chunkUploadChunkOk) {
    Serial.printf("Chunked upload: refused offset=%u confirmed=%u: %s\n",
                  (unsigned)offset, (unsigned)chunkUploadBytes,
                  chunkUploadError.c_str());
    return;
  }
  chunkTimingStartMs = millis();
  chunkTimingFirstFeedMs = 0;
  chunkTimingLastFeedMs = 0;
}

// Reports a failure the writer task hit, in the request that caused it.
static bool chunkWriterHealthy() {
  if (!chunkWriteFailed) return true;
  failChunkUploadIo(chunkWriteFailedOp, chunkWriteErrno,
                    chunkWriteFailedRequested, chunkWriteFailedAccepted);
  return false;
}

/*
  Copies one network buffer into the buffer being filled and, whenever that
  fills, hands it to the writer task and picks up an empty one.

  The copy is the entire cost on this side. Nothing here touches the card, so
  the socket is read again immediately while the previous 64KB is still being
  written - which is the whole point of the second buffer.
*/
static void feedChunkUpload(const uint8_t *data, size_t length) {
  if (!chunkUploadChunkOk) return;
  if (!chunkTimingFirstFeedMs) chunkTimingFirstFeedMs = millis();
  chunkTimingLastFeedMs = millis();
  if (!chunkWriterHealthy()) return;
  size_t consumed = 0;
  while (consumed < length) {
    if (!takeChunkFillBuffer()) {
      failChunkUploadIo("write", ETIMEDOUT, length, consumed);
      return;
    }
    size_t room = CHUNK_WRITE_BUFFER_BYTES - chunkFillUsed;
    size_t take = length - consumed;
    if (take > room) take = room;
    memcpy(chunkFillBuffer + chunkFillUsed, data + consumed, take);
    chunkFillUsed += take;
    consumed += take;
    if (chunkFillUsed == CHUNK_WRITE_BUFFER_BYTES) {
      if (!submitChunkFillBuffer()) {
        failChunkUploadIo("write", ETIMEDOUT, length, consumed);
        return;
      }
      // One yield per full buffer. The old code yielded once per network
      // buffer, which at 1436 bytes a time was a millisecond of dead air
      // every 1.4KB - a tax of its own on a 130MB transfer.
      serviceUiDuringLongHttpTransfer();
      if (!chunkWriterHealthy()) return;
    }
  }
}

static void finishChunkUploadRequest() {
  unsigned long drainStartMs = millis();
  if (chunkUploadChunkOk) {
    // Everything still buffered has to reach the card before the chunk can be
    // acknowledged, or a reported offset would run ahead of the file.
    bool drained = drainChunkWriter();
    if (!chunkWriterHealthy()) { /* reported */ }
    else if (!drained) failChunkUploadIo("write", ETIMEDOUT);
  }
  unsigned long syncStartMs = millis();
  if (chunkUploadChunkOk && chunkUploadFd >= 0) {
    errno = 0;
    if (::fsync(chunkUploadFd) != 0) failChunkUploadIo("sync", errno);
  }
  unsigned long syncEndMs = millis();
  if (chunkUploadChunkOk && chunkTimingStartMs) {
    chunkTiming.chunks++;
    chunkTiming.bytes += (uint32_t)(chunkUploadBytes - chunkUploadBytesAtChunkStart);
    if (chunkTimingPrevEndMs && chunkTimingStartMs > chunkTimingPrevEndMs) {
      chunkTiming.idleMs += (uint32_t)(chunkTimingStartMs - chunkTimingPrevEndMs);
    }
    if (chunkTimingFirstFeedMs) {
      chunkTiming.recvMs += (uint32_t)(chunkTimingLastFeedMs - chunkTimingFirstFeedMs);
      // The wait for the first body byte belongs to the turnaround, not the
      // transfer: it is the request line, headers and TCP handshake.
      chunkTiming.idleMs += (uint32_t)(chunkTimingFirstFeedMs - chunkTimingStartMs);
    }
    chunkTiming.drainMs += (uint32_t)(syncStartMs - drainStartMs);
    chunkTiming.syncMs += (uint32_t)(syncEndMs - syncStartMs);
    chunkTimingPrevEndMs = syncEndMs;
    if (chunkTiming.chunks >= CHUNK_TIMING_REPORT_EVERY) reportChunkTiming();
  }
  if (!chunkUploadChunkOk) rollbackChunkUpload();
  else {
    chunkUploadWriting = false;
    // Progress once per MiB is useful during a long serial capture without
    // logging each network buffer or slowing the transfer.
    if (chunkUploadBytes / (1024UL * 1024UL) !=
        chunkUploadBytesAtChunkStart / (1024UL * 1024UL)) {
      Serial.printf("Chunked upload: synced %u bytes heap=%u\n",
                    (unsigned)chunkUploadBytes, (unsigned)ESP.getFreeHeap());
    }
  }
}

static void abortChunkUploadRequest() {
  // Whatever is in flight must land before the rollback truncates, or the
  // writer would still be appending to a file that has just been rewound.
  drainChunkWriter();
  chunkFillUsed = 0;
  chunkWriteFailed = false;
  rollbackChunkUpload();
  chunkUploadChunkOk = false;
  chunkUploadError = "Chunk upload interrupted; retrying from the last complete chunk";
}

static void handleChunkUploadMultipart() {
  HTTPUpload &upload = webServer.upload();
  chunkUploadLastActivityMs = millis();
  if (upload.status == UPLOAD_FILE_START) {
    beginChunkUploadRequest(webServer.arg("target"),
                            (size_t)strtoul(webServer.arg("offset").c_str(), nullptr, 10),
                            requestAuthorized());
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    feedChunkUpload(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    finishChunkUploadRequest();
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    abortChunkUploadRequest();
  }
}

/*
  The same chunk with none of the multipart wrapping.

  A multipart part costs a boundary header per chunk and, far worse, makes the
  web server scan every single byte of the body looking for that boundary
  before the sketch ever sees it. For a 130MB database that is 130 million
  comparisons that exist only to find a marker the client already told us the
  length of. A raw application/octet-stream body is handed straight through.

  There is one trap. WebServer only calls _parseArguments() on the multipart
  and plain-body paths - never on the raw path (Parsing.cpp) - so
  webServer.arg() is empty here even though the query string is right there in
  the URL. Target and offset therefore travel as headers, which ARE collected.
  The same applies to the response handler for this route, which is why it
  reads its size and CRC from headers too.
*/
static void handleChunkUploadOctetStream() {
  HTTPRaw &raw = webServer.raw();
  chunkUploadLastActivityMs = millis();
  if (raw.status == RAW_START) {
    beginChunkUploadRequest(webServer.header("X-OR-Target"),
                            (size_t)strtoul(webServer.header("X-OR-Offset").c_str(), nullptr, 10),
                            requestAuthorized());
  } else if (raw.status == RAW_WRITE) {
    feedChunkUpload(raw.buf, raw.currentSize);
  } else if (raw.status == RAW_END) {
    finishChunkUploadRequest();
  } else if (raw.status == RAW_ABORTED) {
    abortChunkUploadRequest();
  }
}

/*
  Picks the transport the same way the web server did.

  Both upload routes share one handler function, because the library calls the
  route's single upload callback for a multipart body AND for a raw one. Which
  of the two it chose is not exposed: webServer.upload() and webServer.raw()
  each dereference a unique_ptr that is null until a body of that kind has been
  seen, so a raw POST to /api/upload/chunk - or a multipart one to
  /api/upload/raw - would have crashed the remote outright on a fresh boot.

  The library's own choice is "Content-Type begins with multipart/"
  (Parsing.cpp), so mirroring that exactly is the one test that cannot disagree
  with it. A body posted to the wrong route now simply finds no target and is
  refused, which is what a mismatch deserves.
*/
void handleChunkUploadData() {
  if (webServer.header("Content-Type").startsWith("multipart/")) handleChunkUploadMultipart();
  else handleChunkUploadOctetStream();
}

/*
  Verifies the next slice of a finished upload and reports how far it has got.

  Small enough that each request answers in well under a second even on a slow
  card, so the client's bar moves continuously; large enough that the
  per-request overhead is irrelevant next to the reading.
*/
static const size_t CHUNK_VERIFY_SLICE_BYTES = 2UL * 1024UL * 1024UL;

void handleChunkUploadVerify() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String target = webServer.arg("target");
  if (!target.length() || target != chunkUploadTarget || !chunkUploadTempPath.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"No upload session for this target\"}");
    return;
  }
  chunkUploadLastActivityMs = millis();

  if (chunkVerifyTarget != target) {
    resetChunkUploadVerify();
    // The writer must be finished and the descriptor closed before the file is
    // read back, or the tail of it would not be on the card yet.
    if (chunkUploadFd >= 0) {
      drainChunkWriter();
      if (::fsync(chunkUploadFd) != 0) {
        sendJson(500, "{\"ok\":false,\"error\":\"Could not flush the upload to the card\"}");
        return;
      }
      ::close(chunkUploadFd);
      chunkUploadFd = -1;
    }
    stopChunkWriter();
    chunkVerifyFile = SD.open(chunkUploadTempPath, FILE_READ);
    if (!chunkVerifyFile) {
      sendJson(500, "{\"ok\":false,\"error\":\"Could not read the uploaded file back to verify it\"}");
      return;
    }
    chunkVerifyTarget = target;
    chunkVerifyTotal = chunkUploadBytes;
    Serial.printf("Chunked upload: verifying %u bytes of %s\n",
                  (unsigned)chunkVerifyTotal, target.c_str());
  }

  size_t want = chunkVerifyTotal - chunkVerifyOffset;
  if (want > CHUNK_VERIFY_SLICE_BYTES) want = CHUNK_VERIFY_SLICE_BYTES;
  if (want) {
    uint8_t *buffer = (uint8_t *)ps_malloc(65536);
    size_t bufferBytes = 65536;
    if (!buffer) { buffer = (uint8_t *)malloc(4096); bufferBytes = 4096; }
    if (!buffer) {
      sendJson(500, "{\"ok\":false,\"error\":\"Not enough memory to verify the upload\"}");
      return;
    }
    size_t done = 0;
    while (done < want) {
      size_t ask = want - done;
      if (ask > bufferBytes) ask = bufferBytes;
      int got = chunkVerifyFile.read(buffer, ask);
      if (got <= 0) break;
      chunkVerifyCrc = crc32Update(chunkVerifyCrc, buffer, (size_t)got);
      done += (size_t)got;
      serviceUiDuringLongHttpTransfer();
    }
    free(buffer);
    chunkVerifyOffset += done;
    if (done < want) {
      // The file is shorter than the byte count the transfer acknowledged,
      // which means the card did not keep what it said it had.
      resetChunkUploadVerify();
      sendJson(200, String("{\"ok\":false,\"error\":\"The SD card did not store the file "
                           "correctly (read ") + String((unsigned)(chunkVerifyOffset)) +
                          " of " + String((unsigned)chunkVerifyTotal) + " bytes)\"}");
      return;
    }
  }

  bool done = chunkVerifyOffset >= chunkVerifyTotal;
  bool match = true;
  if (done) {
    chunkVerifyFile.close();
    match = chunkVerifyCrc == chunkUploadCrc;
    Serial.printf("Chunked upload: verified %u bytes of %s, checksum %s\n",
                  (unsigned)chunkVerifyTotal, target.c_str(), match ? "ok" : "WRONG");
    if (!match) resetChunkUploadVerify();
  }
  sendJson(200, String("{\"ok\":") + (done && !match ? "false" : "true") +
                ",\"checked\":" + String((unsigned)chunkVerifyOffset) +
                ",\"total\":" + String((unsigned)chunkVerifyTotal) +
                ",\"done\":" + (done ? "true" : "false") +
                (done && !match
                   ? ",\"error\":\"Upload corrupted on the card (checksum mismatch)\""
                   : "") + "}");
}

void handleChunkUploadFinish() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String target = webServer.arg("target");
  if (!target.length() || target != chunkUploadTarget || !chunkUploadTempPath.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"No upload session for this target\"}");
    return;
  }
  int closeError = 0;
  if (chunkUploadFd >= 0 && ::close(chunkUploadFd) != 0) closeError = errno;
  chunkUploadFd = -1;
  String path = chunkUploadTempPath;
  size_t received = chunkUploadBytes;
  String error;
  bool ok = received > 0;
  if (!ok) error = "Upload was empty";
  if (closeError) {
    ok = false;
    error = String("SD close failed: ") + strerror(closeError);
  }

  // End-to-end integrity check. Nothing previously verified that an upload
  // arrived complete: uploadedWebConfigLooksValid() only inspects the first
  // 768 bytes, so an HTML truncated at 90% still contains <html and the
  // version meta and was installed anyway - which is exactly how a partly
  // transferred WebConfig ends up rendering half a remote image and then
  // garbage. The client sends the byte count and CRC-32 it expects; a
  // mismatch is refused here so it can be retried instead of silently
  // committed. Both are optional so an older client still works.
  if (ok && webServer.hasArg("size")) {
    size_t expected = (size_t)strtoul(webServer.arg("size").c_str(), nullptr, 10);
    if (expected != received) {
      ok = false;
      error = String("Upload incomplete: expected ") + String((unsigned)expected) +
              " bytes but stored " + String((unsigned)received);
    }
  }
  if (ok && webServer.hasArg("crc")) {
    uint32_t expectedCrc = (uint32_t)strtoul(webServer.arg("crc").c_str(), nullptr, 10);
    if (expectedCrc != chunkUploadCrc) {
      ok = false;
      error = "Upload corrupted in transfer (checksum mismatch)";
    }
    // Read the file back off the card and check it again.
    //
    // The CRC above is accumulated over the bytes as they arrive, which proves
    // the transfer was clean and nothing about what actually landed on the SD.
    // A card that writes badly - or runs out of space part way - passes that
    // check and stores a corrupt file, which is exactly the failure being seen:
    // WebConfig installs, reports success, and then renders as garbage or not
    // at all. Re-reading is a few hundred milliseconds against a 1.6MB file and
    // turns a silent corruption into a refusal.
    //
    // A client that walked /api/upload/verify to the end has already done
    // exactly this read, slice by slice, with a progress bar in front of the
    // user. Doing it again here would double a two minute wait for no new
    // information. The decision rests on this firmware's own verify state, not
    // on anything the client claims: the target must match, the whole file must
    // have been covered, and the checksum it arrived at must agree.
    bool alreadyVerified = chunkVerifyTarget == target &&
                           chunkVerifyTotal == received &&
                           chunkVerifyOffset >= chunkVerifyTotal &&
                           chunkVerifyCrc == chunkUploadCrc;
    if (ok && !alreadyVerified) {
      uint32_t storedCrc = 0;
      size_t storedBytes = 0;
      if (!fileCrc32(path, storedCrc, storedBytes)) {
        ok = false;
        error = "Could not read the uploaded file back to verify it";
      } else if (storedBytes != received || storedCrc != chunkUploadCrc) {
        ok = false;
        error = String("The SD card did not store the file correctly (") +
                String((unsigned)storedBytes) + " of " + String((unsigned)received) +
                " bytes, checksum " + (storedCrc == chunkUploadCrc ? "ok" : "wrong") + ")";
      }
    } else if (ok) {
      Serial.println("Chunked upload: read-back already verified slice by slice");
    }
  }

  if (ok && target == "config") {
    ok = runtimeConfigFileLooksValid(path.c_str(), error);
    if (ok) ok = commitRuntimeConfigTemp(error);
  } else if (ok && target == "webconfig") {
    ok = uploadedWebConfigLooksValid(path);
    if (!ok) error = "Not a valid OpenRemote WebConfig file";
    if (ok) {
      SD.remove("/backups/index.previous.html");
      if (SD.exists(WEB_CONFIG_PATH)) SD.rename(WEB_CONFIG_PATH, "/backups/index.previous.html");
      ok = SD.rename(path, WEB_CONFIG_PATH);
      if (!ok) error = "Could not install the uploaded WebConfig";
      // Check what is actually at the destination before declaring success, and
      // put the previous version back if it is wrong. Installing a broken
      // WebConfig is the one failure the user cannot recover from through
      // WebConfig itself - the page they would need is the page that is broken.
      if (ok) {
        uint32_t liveCrc = 0;
        size_t liveBytes = 0;
        if (!fileCrc32(String(WEB_CONFIG_PATH), liveCrc, liveBytes) ||
            liveBytes != received || liveCrc != chunkUploadCrc) {
          ok = false;
          error = "The installed WebConfig did not verify - the previous version has been restored";
          SD.remove(WEB_CONFIG_PATH);
          SD.rename("/backups/index.previous.html", WEB_CONFIG_PATH);
          Serial.printf("WebConfig: install FAILED verification (%u of %u bytes) - rolled back\n",
                        (unsigned)liveBytes, (unsigned)received);
        } else {
          Serial.printf("WebConfig: installed and verified, %u bytes, CRC 0x%08lX\n",
                        (unsigned)liveBytes, (unsigned long)liveCrc);
        }
      }
    }
  } else if (ok && target == "irdb") {
    // A SQLite database begins with a fixed seventeen byte string. Checking it
    // costs one read and stops a mis-picked file from replacing a working
    // database with something the search will never parse.
    File probe = SD.open(path, FILE_READ);
    char header[16] = {0};
    if (probe) { probe.read((uint8_t *)header, sizeof(header)); probe.close(); }
    ok = received >= 65536UL && memcmp(header, "SQLite format 3", 15) == 0;
    if (!ok) {
      error = "That is not an OpenRemote.irdb database - build one in OpenRemote Studio";
    } else {
      bool hadPrevious = SD.exists(IRDB_PATH);
      ok = rollbackExistingIrdb();
      if (ok) {
        ok = SD.rename(path, IRDB_PATH);
        // Put it back if the new one could not be moved into place.
        if (!ok && hadPrevious) SD.rename(IRDB_ROLLBACK_PATH, IRDB_PATH);
      }
      if (!ok) error = "Could not install the database; previous database preserved";
      else {
        loadIrdbMetadata();
        Serial.printf("IRDB installed: %u bytes, %s, %lu devices\n",
                      (unsigned)received, irdbBuildDate,
                      (unsigned long)irdbDeviceCount);
      }
    }
  }

  if (!ok && target != "webconfig") SD.remove(path);
  reportChunkTiming();
  chunkTimingPrevEndMs = 0;
  Serial.printf("Chunked upload: finish target=%s %s received=%u heapFree=%u %s\n",
                target.c_str(), ok ? "committed" : "FAILED",
                (unsigned)received, (unsigned)ESP.getFreeHeap(), ok ? "" : error.c_str());
  closeChunkUploadSession();

  if (!ok) {
    sendJson(400, String("{\"ok\":false,\"error\":\"") + error + "\"}");
    return;
  }
  sendJson(200, String("{\"ok\":true,\"firmwareVersion\":\"") + OPENREMOTE_VERSION_TEXT +
                "\",\"bytes\":" + String((unsigned)received) + "}");
  if (target == "config") scheduleRuntimeReloadAfterSync();
}
