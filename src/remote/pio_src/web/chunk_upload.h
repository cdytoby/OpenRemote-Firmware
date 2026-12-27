#pragma once

#include <Arduino.h>
#include <SD.h>

static const unsigned long CHUNK_UPLOAD_IDLE_TIMEOUT_MS = 120000UL;

/*
  Where the time in a transfer actually goes.

  A 120MB upload runs at ~356KB/s, which is 538ms for each 192KB chunk, and
  guessing at which part of that is the slow one has already cost one wrong fix
  (4.90 moved the SD writer to another core on the theory that it was starving
  the socket; the transfer rate did not move). So each chunk is now timed in
  four parts and the averages reported every so often:

    idle  - between one chunk being acknowledged and the next arriving. This is
            the client's turnaround plus a fresh TCP connection, because the
            web server sends "Connection: close" on every response.
    recv  - first body byte to last. TCP-window bound if anything is.
    drain - waiting for the SD writer to finish what is still buffered.
    sync  - fsync, which forces the FAT and directory entry out.

  Whatever dominates is the thing worth fixing, and the numbers also say what a
  different chunk size would buy: total = bytes/recvRate + chunks*(fixed cost).
*/
struct ChunkUploadTiming {
  uint32_t chunks;
  uint32_t bytes;
  uint32_t idleMs;
  uint32_t recvMs;
  uint32_t drainMs;
  uint32_t syncMs;
};

static const uint32_t CHUNK_TIMING_REPORT_EVERY = 32;

extern volatile bool chunkUploadSessionActive;
extern bool chunkUploadRadioBoosted;
extern String chunkUploadTarget;
extern String chunkUploadTempPath;
extern int chunkUploadFd;
extern bool chunkUploadWriting;
extern unsigned long chunkUploadLastActivityMs;
extern size_t chunkUploadBytes;
extern uint32_t chunkUploadCrc;
extern uint32_t chunkUploadCrcAtChunkStart;
extern ChunkUploadTiming chunkTiming;
extern unsigned long chunkTimingPrevEndMs;
extern unsigned long chunkTimingStartMs;
extern unsigned long chunkTimingFirstFeedMs;
extern unsigned long chunkTimingLastFeedMs;
extern String chunkVerifyTarget;
extern File chunkVerifyFile;
extern size_t chunkVerifyOffset;
extern size_t chunkVerifyTotal;
extern uint32_t chunkVerifyCrc;
extern size_t chunkUploadBytesAtChunkStart;
extern bool chunkUploadChunkOk;
extern String chunkUploadError;

void reportChunkTiming();
String chunkUploadTempPathFor(const String &target);
void setChunkUploadRadioBoost(bool on);
void resetChunkUploadVerify();
void closeChunkUploadSession();
void failChunkUploadIo(const char *operation, int error, size_t requested = 0,
                       size_t accepted = 0);
void rollbackChunkUpload();
bool openChunkUploadFile();
