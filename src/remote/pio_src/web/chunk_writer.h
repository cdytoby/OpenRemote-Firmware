#pragma once

#include <Arduino.h>

/*
  Double-buffered SD writer.

  Receiving and writing used to take turns on one task: the web server handed
  over a network buffer, that buffer was written to the card, and only then was
  the next one read from the socket. The card and the radio were therefore idle
  in alternation, each waiting for the other, and 130MB of that came out at
  170KB/s.

  Two large buffers let them overlap. The HTTP task fills one while this task
  writes the other, and they swap through a pair of queues - "ready" carries a
  full buffer to the writer, "free" carries an empty one back. There are exactly
  two buffers and they are always in one place or the other, so memory is fixed
  at 128KB of PSRAM no matter how large the file is.

  The writer is the ONLY thing that touches the staging file while a transfer is
  running, so nothing is shared beyond the buffers and the two queues, and no
  lock is needed: the HTTP task reads chunkUploadBytes and chunkUploadCrc only
  after drainChunkWriter() has confirmed the writer is idle.
*/
/*
  16KB of INTERNAL, DMA-capable memory each - not 64KB of PSRAM.

  4.88 allocated these with ps_malloc, on the reasonable-sounding grounds that
  the board has 8MB of PSRAM going spare and 128KB is most of the free internal
  heap. That was wrong, and it is what has been throwing errno 5 across every
  large upload since.

  sdmmc_write_sectors() only hands a buffer straight to DMA when it is aligned
  AND not in external RAM - ESP32-S3 does not define
  SOC_SDMMC_PSRAM_DMA_CAPABLE, so a PSRAM source always fails that test.
  Everything else goes down the bounce path, which for each write calls
  heap_caps_malloc(MALLOC_CAP_DMA) for an INTERNAL staging buffer, memcpies
  through it, and writes in unaligned_multi_block_rw_max_chunk_size pieces -
  16 sectors, 8KB, for SDSPI. So every 64KB "write from PSRAM" was really an
  internal allocation plus a copy of every byte plus eight separate transfers,
  and when that allocation failed under heap pressure it returned ESP_ERR_NO_MEM
  and surfaced as EIO. Hence the correlation the logs show: every single write
  failure sits at 74-82KB free internal heap against an ~84KB baseline, and the
  partial counts are always multiples of 8KB (accepted=32768 is four bounce
  iterations landing and the fifth failing to allocate).

  Internal DMA memory skips all of it: no per-write allocation to fail, no copy,
  and the whole buffer goes out in one multi-block transfer. Smaller because
  internal heap is the scarce one, and 16KB is still 32 sectors - large enough
  that per-call overhead is irrelevant.
*/
static const size_t CHUNK_WRITE_BUFFER_BYTES = 16UL * 1024UL;

extern volatile bool chunkWriteFailed;
extern volatile int chunkWriteErrno;
extern volatile size_t chunkWriteFailedRequested;
extern volatile size_t chunkWriteFailedAccepted;
extern const char *chunkWriteFailedOp;
extern uint8_t *chunkFillBuffer;
extern size_t chunkFillUsed;

bool startChunkWriter();
bool submitChunkFillBuffer();
bool takeChunkFillBuffer();
bool drainChunkWriter();
void stopChunkWriter();
