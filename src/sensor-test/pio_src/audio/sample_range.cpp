#include "audio/sample_range.h"

void SampleRange::add(const int32_t *slots, size_t count) {
  for (size_t i = 0; i < count; i++) {
    int32_t sample = slots[i] >> 8;     // 24-bit sample left-aligned in 32 bits
    if (sample < lo) lo = sample;
    if (sample > hi) hi = sample;
    if (sample != 0) nonZeroCount++;
    totalCount++;
  }
}
