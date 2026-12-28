#pragma once

#include <Arduino.h>

#include "audio/microphone.h"

// Follows the loudness of the running microphone for the dashboard.
class MicrophoneMeter {
public:
  void start();
  void sample();
  void resetPeak() { peakSpan = 0; }

  bool running() const { return microphone.running(); }
  bool hearsSound() const { return peakSpan > 8; }
  int32_t peak() const { return peakSpan; }
  float level() const { return smoothedLevel; }

private:
  Microphone microphone;
  float smoothedLevel = 0.0f;           // 0..1 smoothed
  int32_t peakSpan = 0;
};
