#include "bluetooth/atvv_tx_callbacks.h"

#include <Arduino.h>
#include <BLEDevice.h>

#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_stream.h"

void OpenRemoteAtvvTxCallbacks::onWrite(BLECharacteristic *characteristic) {
  String value = characteristic ? characteristic->getValue() : String();
  if (!value.length()) return;
  uint8_t opcode = (uint8_t)value[0];
  if (opcode == ATVV_MIC_OPEN) atvvMicOpenPending = true;
  else if (opcode == ATVV_MIC_CLOSE) {
    atvvMicCloseStreamId = value.length() > 1 ? (uint8_t)value[1] : 0xFF;
    atvvMicClosePending = true;
  } else if (opcode == ATVV_GET_CAPS) {
    if (value.length() >= 3) {
      atvvHostSpecVersion = ((uint16_t)(uint8_t)value[1] << 8) |
                            (uint8_t)value[2];
    }
    // Bytes 3-4 sit between the version and the interaction-model byte this
    // code already reads at [5], and have never been looked at. In every
    // ATVV GET_CAPS seen so far they are the host's supported-codec field.
    // Decoding is a guess; PRINTING is not, so the raw bytes go to the log
    // either way. 8kHz ADPCM is all this firmware sends today, and the
    // microphone samples at 16kHz and is downsampled to reach it - so if a
    // host advertises a 16kHz codec there is real quality being thrown away,
    // and this is the line that will prove it one way or the other.
    atvvHostCodecs = value.length() >= 5
      ? (uint16_t)(((uint16_t)(uint8_t)value[3] << 8) | (uint8_t)value[4])
      : 0;
    atvvHostInteractionModels = value.length() >= 6
      ? (uint8_t)value[5]
      : ATVV_INTERACTION_ON_REQUEST;
    atvvCapsRequestPending = true;
    atvvCapsSeenThisConnection = true;
    Serial.printf("ATVV HOST CAPS: version=%u.%u codecField=0x%04X models=0x%02X raw=",
                  atvvHostSpecVersion >> 8, atvvHostSpecVersion & 0xFF,
                  atvvHostCodecs, atvvHostInteractionModels);
    for (size_t i = 0; i < value.length(); i++) Serial.printf(" %02X", (uint8_t)value[i]);
    Serial.printf("  (we advertise codec 0x%02X = ADPCM 8kHz)\n", ATVV_CODEC_ADPCM_8KHZ);
  }
#if OPENREMOTE_ATVV_DEBUG
  Serial.printf("ATVV TX write (%u):", (unsigned)value.length());
  for (size_t i = 0; i < value.length(); i++) {
    Serial.printf(" %02X", (uint8_t)value[i]);
  }
  Serial.printf("  %s\n", atvvOpcodeName(opcode, true));
  if (opcode == ATVV_GET_CAPS) {
    Serial.println("ATVV discovery confirmed: Chromecast requested capabilities; response queued");
  } else if (opcode == ATVV_MIC_OPEN) {
    Serial.println("ATVV microphone open observed; 8 kHz ADPCM stream queued");
  }
#endif
}

OpenRemoteAtvvTxCallbacks atvvTxCallbacks;
