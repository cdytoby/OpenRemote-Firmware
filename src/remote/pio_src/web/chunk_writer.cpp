#include "web/chunk_writer.h"

#include <Arduino.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include "storage/crc32.h"
#include "web/chunk_upload.h"

static const uint8_t CHUNK_WRITE_BUFFER_COUNT = 2;

struct ChunkWriteBlock {
  uint8_t *data;
  size_t length;
};

static uint8_t *chunkWriteBuffers[CHUNK_WRITE_BUFFER_COUNT] = {nullptr, nullptr};
static QueueHandle_t chunkWriteReadyQueue = nullptr;
static QueueHandle_t chunkWriteFreeQueue = nullptr;
static TaskHandle_t chunkWriteTask = nullptr;
static volatile bool chunkWriteRunning = false;

// Set by the writer task, read by the HTTP task after a drain. The writer
// cannot build the error String itself - failChunkUploadIo() belongs to the
// request - so it records what went wrong and the HTTP task reports it.
volatile bool chunkWriteFailed = false;
volatile int chunkWriteErrno = 0;
volatile size_t chunkWriteFailedRequested = 0;
volatile size_t chunkWriteFailedAccepted = 0;
const char *chunkWriteFailedOp = "write";

// The buffer the HTTP side is currently filling, and how much is in it.
uint8_t *chunkFillBuffer = nullptr;
size_t chunkFillUsed = 0;

static void chunkWriteWorker(void *);

bool startChunkWriter() {
  if (chunkWriteTask) return true;
  chunkWriteFailed = false;
  chunkWriteErrno = 0;
  chunkWriteFailedOp = "write";
  chunkFillBuffer = nullptr;
  chunkFillUsed = 0;
  for (uint8_t i = 0; i < CHUNK_WRITE_BUFFER_COUNT; i++) {
    if (!chunkWriteBuffers[i]) {
      // MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL is the whole point - see the note
      // on CHUNK_WRITE_BUFFER_BYTES. PSRAM here silently costs a copy of every
      // byte and an allocation that can fail mid-transfer.
      chunkWriteBuffers[i] = (uint8_t *)heap_caps_malloc(
        CHUNK_WRITE_BUFFER_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
      if (!chunkWriteBuffers[i]) {
        // Still works from PSRAM, just back on the bounce path. Said out loud
        // rather than silently, because it changes both speed and failure rate.
        chunkWriteBuffers[i] = (uint8_t *)ps_malloc(CHUNK_WRITE_BUFFER_BYTES);
        if (chunkWriteBuffers[i]) {
          Serial.printf("Chunked upload: no internal DMA memory for a %uKB "
                        "buffer, falling back to PSRAM (slower, and writes can "
                        "fail under heap pressure)\n",
                        (unsigned)(CHUNK_WRITE_BUFFER_BYTES / 1024));
        }
      }
      if (!chunkWriteBuffers[i]) {
        Serial.printf("Chunked upload: no room for a %uKB write buffer "
                      "(heap=%u psram=%u)\n",
                      (unsigned)(CHUNK_WRITE_BUFFER_BYTES / 1024),
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
        return false;
      }
      if (!esp_ptr_external_ram(chunkWriteBuffers[i]) && i == 0) {
        Serial.printf("Chunked upload: %u x %uKB internal DMA write buffers\n",
                      (unsigned)CHUNK_WRITE_BUFFER_COUNT,
                      (unsigned)(CHUNK_WRITE_BUFFER_BYTES / 1024));
      }
    }
  }
  chunkWriteReadyQueue = xQueueCreate(CHUNK_WRITE_BUFFER_COUNT, sizeof(ChunkWriteBlock));
  chunkWriteFreeQueue = xQueueCreate(CHUNK_WRITE_BUFFER_COUNT, sizeof(uint8_t *));
  if (!chunkWriteReadyQueue || !chunkWriteFreeQueue) return false;
  for (uint8_t i = 0; i < CHUNK_WRITE_BUFFER_COUNT; i++) {
    uint8_t *slot = chunkWriteBuffers[i];
    xQueueSend(chunkWriteFreeQueue, &slot, 0);
  }
  /*
    Core 1, at the same priority as the Arduino loop. Both halves of that
    matter and the first was learned the expensive way.

    This ran on core 0 next to the HTTP worker at one priority above it, on the
    assumption that an SD write blocks on hardware and hands the CPU back. It
    does not: esp_driver_sdspi uses spi_device_polling_transmit() throughout,
    including the loop that waits for the card to stop being busy, so a write
    BUSY-WAITS. At a higher priority on the same core it therefore pinned core
    0 for the duration of every 64KB block, the HTTP task could not call
    readBytes(), and the TCP receive window - 5760 bytes, a compile-time
    constant in the prebuilt lwIP - stayed shut until it was let go. Measured
    on a 114MB transfer: 2.2ms of real network round trip behaving like 15.4ms,
    which is precisely 5760 bytes per stalled window.

    Core 1 leaves core 0 to the HTTP task alone, which is what makes the
    overlap real rather than nominal. Equal priority rather than higher because
    a busy-waiting task ABOVE the Arduino loop would take core 1 outright and
    freeze LVGL for the whole upload; at the same priority the scheduler slices
    between them every tick and the progress bar keeps moving. The card is not
    the limit here - it absorbs far more than the network delivers - so giving
    it half a core costs nothing.
  */
  chunkWriteRunning = true;
  BaseType_t created = xTaskCreatePinnedToCore(chunkWriteWorker, "or_sdwrite",
                                               4096, nullptr, 1, &chunkWriteTask, 1);
  if (created != pdPASS) {
    chunkWriteTask = nullptr;
    chunkWriteRunning = false;
    return false;
  }
  return true;
}

/*
  Clears a poisoned file handle, which is the only way to survive a card glitch.

  FatFs makes a write error STICKY. A failed disk write calls ABORT(), which
  sets fp->err (ff.c:237); f_write then checks fp->err on entry and returns
  immediately for ever after (ff.c:4069), and so does f_lseek (ff.c:4966). Only
  f_open clears it (ff.c:3881).

  So one transient error from the card does not cost one write - it kills the
  handle. Every later write comes back EIO having accepted nothing, which is
  precisely the "requested=16384 accepted=0" in the logs. It also means 4.90's
  recovery, which seeked back to the confirmed offset and retried, never had a
  chance: the seek fails for exactly the same reason as the write.

  Reopening at the byte count the card is known to hold is the whole fix. The
  chunk survives, and the transfer does not lose a megabyte to a glitch that
  cleared in microseconds.
*/
static bool reopenChunkWriteFd() {
  if (chunkUploadFd >= 0) {
    ::close(chunkUploadFd);
    chunkUploadFd = -1;
  }
  String path = String("/sd") + chunkUploadTempPath;
  errno = 0;
  int fd = ::open(path.c_str(), O_WRONLY | O_CREAT, 0666);
  if (fd < 0) return false;
  // Everything past the confirmed count is unwritten or unreliable.
  if (::ftruncate(fd, (off_t)chunkUploadBytes) != 0 ||
      ::lseek(fd, (off_t)chunkUploadBytes, SEEK_SET) != (off_t)chunkUploadBytes) {
    ::close(fd);
    return false;
  }
  chunkUploadFd = fd;
  return true;
}

static void chunkWriteWorker(void *) {
  for (;;) {
    ChunkWriteBlock block;
    if (xQueueReceive(chunkWriteReadyQueue, &block, portMAX_DELAY) != pdTRUE) continue;
    // A null block is the shutdown signal from stopChunkWriter().
    if (!block.data) break;
    // After a failure the remaining blocks are swallowed rather than written:
    // the chunk is being rolled back anyway, and appending more of it would
    // only put bytes past the offset the client will resume from.
    if (!chunkWriteFailed && chunkUploadFd >= 0) {
      size_t accepted = 0;
      uint8_t stalls = 0;
      while (accepted < block.length) {
        errno = 0;
        ssize_t written = ::write(chunkUploadFd, block.data + accepted,
                                  block.length - accepted);
        int error = errno;
        if (written < 0 && error == EINTR) {
          vTaskDelay(1);
          continue;
        }
        if (written <= 0) {
          // Reopen, do not seek - see reopenChunkWriteFd(). A card that keeps
          // refusing a freshly opened handle is a real failure and still fails
          // the chunk, with the whole recovery path behind it unchanged.
          if (++stalls <= 6) {
            vTaskDelay(pdMS_TO_TICKS(5));
            if (reopenChunkWriteFd()) continue;
          }
          chunkWriteErrno = error ? error : EIO;
          chunkWriteFailedOp = "write";
          chunkWriteFailedRequested = block.length;
          chunkWriteFailedAccepted = accepted;
          chunkWriteFailed = true;
          break;
        }
        if (stalls) {
          Serial.printf("Chunked upload: card glitched %u time(s) at %u, "
                        "handle reopened, chunk intact\n",
                        (unsigned)stalls, (unsigned)chunkUploadBytes);
          stalls = 0;
        }
        // Only bytes the card has actually taken are counted, so a short or
        // failed write leaves chunkUploadBytes telling the truth. The HTTP
        // task reads these two only after drainChunkWriter(), which is why
        // no lock is needed around them.
        chunkUploadCrc = crc32Update(chunkUploadCrc, block.data + accepted,
                                     (size_t)written);
        accepted += (size_t)written;
        chunkUploadBytes += (size_t)written;
      }
    }
    // Hand the buffer back even after a failure: the HTTP task drains by
    // waiting for every buffer to return, and would otherwise wait forever.
    xQueueSend(chunkWriteFreeQueue, &block.data, portMAX_DELAY);
    // One yield per 64KB block, which is all the idle task on this core needs
    // to stay fed. Yielding any more often is pure overhead at this size.
    vTaskDelay(1);
  }
  chunkWriteRunning = false;
  vTaskDelete(nullptr);
}

// Hands the buffer being filled to the writer and takes an empty one back.
bool submitChunkFillBuffer() {
  if (!chunkFillBuffer || !chunkFillUsed) return true;
  ChunkWriteBlock block = {chunkFillBuffer, chunkFillUsed};
  if (xQueueSend(chunkWriteReadyQueue, &block, pdMS_TO_TICKS(20000)) != pdTRUE) return false;
  chunkFillBuffer = nullptr;
  chunkFillUsed = 0;
  return true;
}

bool takeChunkFillBuffer() {
  if (chunkFillBuffer) return true;
  uint8_t *slot = nullptr;
  if (xQueueReceive(chunkWriteFreeQueue, &slot, pdMS_TO_TICKS(20000)) != pdTRUE) return false;
  chunkFillBuffer = slot;
  chunkFillUsed = 0;
  return true;
}

// Blocks until every submitted buffer has reached the card.
bool drainChunkWriter() {
  if (!chunkWriteTask) return true;
  if (!submitChunkFillBuffer()) return false;
  // Both buffers back in the free queue means the writer has nothing left.
  uint8_t *slots[CHUNK_WRITE_BUFFER_COUNT];
  uint8_t held = 0;
  while (held < CHUNK_WRITE_BUFFER_COUNT) {
    if (xQueueReceive(chunkWriteFreeQueue, &slots[held], pdMS_TO_TICKS(20000)) != pdTRUE) {
      for (uint8_t i = 0; i < held; i++) xQueueSend(chunkWriteFreeQueue, &slots[i], 0);
      return false;
    }
    held++;
  }
  for (uint8_t i = 0; i < held; i++) xQueueSend(chunkWriteFreeQueue, &slots[i], 0);
  return !chunkWriteFailed;
}

void stopChunkWriter() {
  if (!chunkWriteTask) return;
  // Drain first. The buffers are freed at the end of this function, and the
  // writer is holding one of them until it has finished with it - waiting only
  // for the poison block would race that, because the poison can sit behind a
  // block still being written.
  drainChunkWriter();
  ChunkWriteBlock poison = {nullptr, 0};
  xQueueSend(chunkWriteReadyQueue, &poison, pdMS_TO_TICKS(2000));
  // The task deletes itself once it sees the poison block.
  for (uint16_t waited = 0; waited < 300 && chunkWriteRunning; waited++) delay(10);
  if (chunkWriteRunning) {
    // Never reached in practice, but freeing buffers out from under a live
    // task would corrupt the card rather than just fail the upload.
    Serial.println("Chunked upload: SD writer did not stop; leaking its buffers");
    chunkWriteTask = nullptr;
    chunkWriteReadyQueue = nullptr;
    chunkWriteFreeQueue = nullptr;
    for (uint8_t i = 0; i < CHUNK_WRITE_BUFFER_COUNT; i++) chunkWriteBuffers[i] = nullptr;
    chunkFillBuffer = nullptr;
    chunkFillUsed = 0;
    return;
  }
  chunkWriteTask = nullptr;
  if (chunkWriteReadyQueue) { vQueueDelete(chunkWriteReadyQueue); chunkWriteReadyQueue = nullptr; }
  if (chunkWriteFreeQueue) { vQueueDelete(chunkWriteFreeQueue); chunkWriteFreeQueue = nullptr; }
  for (uint8_t i = 0; i < CHUNK_WRITE_BUFFER_COUNT; i++) {
    if (chunkWriteBuffers[i]) { free(chunkWriteBuffers[i]); chunkWriteBuffers[i] = nullptr; }
  }
  chunkFillBuffer = nullptr;
  chunkFillUsed = 0;
}
