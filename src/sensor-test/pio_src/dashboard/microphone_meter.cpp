#include "dashboard/microphone_meter.h"

#include "audio/sample_range.h"

// The microphone shares SD_SCK / SD_MOSI / SD_MISO with the card, so this can
// only run once the self-test's SD stage has released the bus. It is started
// once and left running for the life of the dashboard.
void MicrophoneMeter::start() {
  Microphone::power(true);
  microphone.start();
}

// Non-blocking: a zero timeout means a quiet moment costs nothing rather than
// stalling the whole UI loop waiting for a full DMA buffer.
void MicrophoneMeter::sample() {
  if (!running()) return;
  static int32_t samples[128];
  size_t count = microphone.read(samples, 128, 0);
  if (count == 0) return;

  SampleRange range;
  range.add(samples, count);
  if (range.span() > peakSpan) peakSpan = range.span();

  // Full scale for a 24-bit slot is 2^23. Scaled so ordinary speech lands
  // mid-bar rather than pinning at either end.
  float level = (float)range.span() / 200000.0f;
  if (level > 1.0f) level = 1.0f;
  // Fast attack, slow decay - a meter that falls instantly is unreadable.
  smoothedLevel = (level > smoothedLevel) ? level : (smoothedLevel * 0.85f + level * 0.15f);
}
