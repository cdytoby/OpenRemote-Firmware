#include "selftest/microphone_test.h"

#include <Arduino.h>

#include "audio/microphone.h"
#include "audio/sample_range.h"

// ---------------------------------------------------------------------------
// I2S microphone test
//
// GPIO45 powers the microphone. It also drives indicator LED D3, so the LED
// lighting is a useful visual confirmation that mic power is actually applied.
//
// Note for anyone reading the KiCad files: the netlist shows MIC1's VDD pin on
// a net called MIC_VDD and GPIO45 on a net called Net-(D3-A), which makes them
// look separate. They are not - the copper joins at D3's anode pad, so the two
// net names describe one physical node. Verified by measurement on real
// hardware, and by the routing (a MIC_VDD track endpoint lands exactly on
// D3 pad 2). Do not "fix" this based on the net names alone.
//
// The mic shares SD_SCK / SD_MOSI / SD_MISO with the card through R45/R46/R47,
// so the SD card test must finish and release the bus before this runs.
// ---------------------------------------------------------------------------

static const uint8_t READ_PASSES = 4;
static const uint32_t READ_TIMEOUT_MS = 200;

static bool startMicrophone(Microphone &microphone) {
  switch (microphone.start()) {
    case Microphone::StartResult::Started:
      return true;
    case Microphone::StartResult::NoChannel:
      Serial.println("      MIC FAIL - could not allocate an I2S channel");
      return false;
    case Microphone::StartResult::ChannelNotStarted:
      Serial.println("      MIC FAIL - I2S standard mode would not start");
      return false;
  }
  return false;
}

static SampleRange recordSamples(Microphone &microphone) {
  static int32_t samples[256];
  SampleRange range;
  for (uint8_t pass = 0; pass < READ_PASSES; pass++) {
    range.add(samples, microphone.read(samples, 256, READ_TIMEOUT_MS));
  }
  return range;
}

static bool judgeSamples(const SampleRange &range) {
  if (range.total() == 0) {
    Serial.println("      MIC FAIL - I2S started but returned no samples at all");
    return false;
  }

  Serial.printf("      %lu samples, min %ld, max %ld, peak-to-peak %ld, %lu non-zero\n",
                (unsigned long)range.total(), (long)range.lowest(), (long)range.highest(),
                (long)range.span(), (unsigned long)range.nonZero());

  // A live mic always dithers by at least a few LSB. A dead line reads as a
  // single unchanging value - all zeros when idle-low, all -1 when idle-high.
  if (range.span() < 8 || range.nonZero() == 0) {
    Serial.println("      MIC FAIL - data line is static, no audio present");
    Serial.println("      check: is LED D3 lit? if not, GPIO45 is not delivering");
    Serial.println("      mic power. if it IS lit, suspect MIC1 solder joints or");
    Serial.println("      R45/R46/R47 (SCK/WS/DATA to the shared SD bus).");
    return false;
  }
  Serial.println("      microphone is producing live audio - pass");
  return true;
}

bool testMicrophone() {
  Serial.println();
  Serial.println("[extra] I2S microphone");

  Microphone microphone;
  Microphone::power(true);
  if (!startMicrophone(microphone)) {
    Microphone::power(false);
    return false;
  }

  SampleRange range = recordSamples(microphone);
  microphone.stop();
  Microphone::power(false);
  return judgeSamples(range);
}
