#pragma once

#include <Arduino.h>

// The lowest and highest of a run of microphone samples.
class SampleRange {
public:
  void add(const int32_t *slots, size_t count);

  uint32_t total() const { return totalCount; }
  uint32_t nonZero() const { return nonZeroCount; }
  int32_t lowest() const { return lo; }
  int32_t highest() const { return hi; }
  int32_t span() const { return hi - lo; }

private:
  int32_t lo = INT32_MAX;
  int32_t hi = INT32_MIN;
  uint32_t nonZeroCount = 0;
  uint32_t totalCount = 0;
};
