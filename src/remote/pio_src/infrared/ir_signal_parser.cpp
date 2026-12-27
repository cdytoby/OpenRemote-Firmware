#include "infrared/ir_signal_parser.h"

#include <Arduino.h>

#include "model/device.h"

uint32_t parseFlipperHex(const char *text) {
  if (!text) return 0;
  uint32_t value = 0;
  uint8_t shift = 0;
  while (*text && shift < 32) {
    while (*text == ' ') text++;
    if (!*text) break;
    char *end = nullptr;
    uint32_t byteValue = strtoul(text, &end, 16);
    if (end == text) break;
    value |= (byteValue & 0xFFU) << shift;
    shift += 8;
    text = end;
  }
  return value;
}

bool loadRawTimings(DeviceCommand &target, const char *text) {
  if (!text || !text[0]) return false;
  uint16_t count = 0;
  const char *cursor = text;
  while (*cursor && count < 1024) {
    while (*cursor == ' ') cursor++;
    if (!*cursor) break;
    char *end = nullptr;
    strtoul(cursor, &end, 10);
    if (end == cursor) return false;
    count++;
    cursor = end;
  }
  if (!count) return false;

  size_t bytes = count * sizeof(uint16_t);
  target.rawTimings = (uint16_t *)ps_malloc(bytes);
  if (!target.rawTimings) target.rawTimings = (uint16_t *)malloc(bytes);
  if (!target.rawTimings) return false;

  cursor = text;
  for (uint16_t i = 0; i < count; i++) {
    while (*cursor == ' ') cursor++;
    char *end = nullptr;
    uint32_t duration = strtoul(cursor, &end, 10);
    if (end == cursor) {
      free(target.rawTimings);
      target.rawTimings = nullptr;
      return false;
    }
    target.rawTimings[i] = (uint16_t)min(duration, (uint32_t)65535);
    cursor = end;
  }
  target.rawCount = count;
  return true;
}

// Pronto Hex: a space-separated list of 4-digit hex words. word[0] must be
// 0x0000 (the "raw, learned" format - the only one interpreted here; the
// 0100+ preset-carrier formats use a completely different, protocol-specific
// meaning for the remaining words, so they are rejected outright rather than
// silently mis-decoded as burst-pair timings, which is what would happen if
// this just treated every format the same). word[1] is a carrier-frequency
// divisor (Hz = 4145146 / word[1]); word[2]/word[3] are the once/repeat
// burst-pair counts, and every remaining word is a burst duration in carrier
// cycles, not microseconds - that conversion happens here so the result is
// indistinguishable from any other raw-timing command once loaded, and
// nothing downstream (transmit, held-repeat, WebConfig, Studio) needs to
// know a command originated as Pronto at all.
//
// Only the "once" section is kept. This firmware's held-button repeat
// already just re-sends the same array for every raw-timing command
// regardless of source, so a Pronto code's distinct repeat section has no
// home in the data model without a larger change - not attempted here.
// The repeat section is still walked and range-checked below (its own
// values discarded) purely so a code that claims N2 repeat pairs but is
// truncated before actually supplying them is rejected as malformed,
// instead of loading a half-complete "once" section as if it were whole.
bool loadProntoTimings(DeviceCommand &target, const char *text) {
  if (!text || !text[0]) return false;
  const char *cursor = text;
  uint16_t header[4];
  for (uint8_t i = 0; i < 4; i++) {
    while (*cursor == ' ') cursor++;
    if (!*cursor) return false;
    char *end = nullptr;
    unsigned long value = strtoul(cursor, &end, 16);
    if (end == cursor || value > 0xFFFFUL) return false;
    header[i] = (uint16_t)value;
    cursor = end;
  }
  if (header[0] != 0x0000 || header[1] == 0) return false;
  uint32_t carrierHz = 4145146UL / header[1];
  if (carrierHz < 20000UL || carrierHz > 60000UL) return false;

  uint32_t onceCount = (uint32_t)header[2] * 2UL;
  uint32_t repeatCount = (uint32_t)header[3] * 2UL;
  if (!onceCount || onceCount > 1024UL) return false;

  size_t bytes = onceCount * sizeof(uint16_t);
  uint16_t *timings = (uint16_t *)ps_malloc(bytes);
  if (!timings) timings = (uint16_t *)malloc(bytes);
  if (!timings) return false;

  for (uint32_t i = 0; i < onceCount; i++) {
    while (*cursor == ' ') cursor++;
    if (!*cursor) { free(timings); return false; }
    char *end = nullptr;
    unsigned long cycles = strtoul(cursor, &end, 16);
    if (end == cursor) { free(timings); return false; }
    uint32_t microseconds =
      (uint32_t)(((uint64_t)cycles * 1000000ULL + carrierHz / 2) / carrierHz);
    timings[i] = (uint16_t)min(microseconds, (uint32_t)65535);
    cursor = end;
  }
  for (uint32_t i = 0; i < repeatCount; i++) {
    while (*cursor == ' ') cursor++;
    if (!*cursor) { free(timings); return false; }
    char *end = nullptr;
    strtoul(cursor, &end, 16);
    if (end == cursor) { free(timings); return false; }
    cursor = end;
  }

  free(target.rawTimings);
  target.rawTimings = timings;
  target.rawCount = (uint16_t)onceCount;
  target.frequencyKhz = (uint16_t)constrain((int)(carrierHz / 1000UL), 20, 60);
  return true;
}
