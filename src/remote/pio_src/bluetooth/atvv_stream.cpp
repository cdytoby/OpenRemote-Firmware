#include "bluetooth/atvv_stream.h"

#include <Arduino.h>
#include "bluetooth/atvv_test_audio.h"

#include "audio/microphone.h"
#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_service.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "settings/user_settings.h"

static TaskHandle_t atvvAudioTaskHandle = nullptr;
SemaphoreHandle_t atvvNotifyMutex = nullptr;
static bool atvvStreamUsesTestAudio = false;

AtvvVoiceState atvvVoiceState = ATVV_VOICE_IDLE;
volatile bool atvvMicOpenPending = false;
volatile bool atvvMicClosePending = false;
volatile uint8_t atvvMicCloseStreamId = 0xFF;
volatile bool atvvCapsRequestPending = false;
volatile uint32_t atvvNotifyFailures = 0;
static uint32_t atvvFramesDroppedThisStream = 0;
volatile bool atvvAudioStarted = false;
bool atvvVoiceReleasePending = false;
uint8_t atvvStreamId = 0;
uint8_t atvvNextStreamId = 1;
static volatile uint32_t atvvAudioFrameNumber = 0;
static volatile size_t atvvTestAudioOffset = 0;
static volatile bool atvvTestAudioFinished = false;
unsigned long atvvSearchRequestedMs = 0;
unsigned long atvvStopAfterMs = 0;
unsigned long atvvAudioStartedMs = 0;
static volatile unsigned long atvvNextAudioFrameMs = 0;

static void ensureAtvvAudioTask();

bool atvvStartAudio(uint8_t reason, uint8_t streamId) {
  if (!atvvRx || !atvvRxCccd || !atvvRxCccd->getNotifications()) {
    // Reported as "voice works on a new connection but not after the TV is
    // turned off and back on". HID keeps working because it is a separate
    // service; ATVV needs the peer to have notifications enabled on the audio
    // characteristic, and that subscription is per-connection state the client
    // owns - the remote cannot turn it on for it. Printing the whole picture
    // here distinguishes "the peer never re-subscribed" from "our
    // characteristic objects were rebuilt underneath it".
    Serial.printf("ATVV AUDIO_START refused: RX=%s CTL=%s connected=%s bonded=%s "
                  "- the peer has not enabled audio notifications on this connection\n",
                  (atvvRxCccd && atvvRxCccd->getNotifications()) ? "notify" : "off",
                  (atvvCtlCccd && atvvCtlCccd->getNotifications()) ? "notify" : "off",
                  bleConnected ? "yes" : "no", bleBonded ? "yes" : "no");
    return false;
  }
  if (!atvvFormatUsable) {
    Serial.printf("ATVV AUDIO_START refused: MTU too small for a sustainable "
                  "frame rate (%u byte frames every %ums). The peer never "
                  "completed an MTU exchange, so every notification would fail "
                  "with BLE_HS_ENOMEM.\n",
                  (unsigned)atvvFrameBytes, (unsigned)atvvFrameIntervalMs);
    return false;
  }
  if (!atvvRxPeerSubscribed) {
    // The descriptor cache said yes and the peer never actually subscribed on
    // this connection - the silent reconnect failure. Logged rather than
    // blocked, so this build reports the fault without changing what is sent.
    Serial.printf("ATVV WARNING: audio starting with a stale subscription "
                  "(cccd=notify but no subscribe event this connection; CTL peer=%s). "
                  "Frames will go nowhere.\n",
                  atvvCtlPeerSubscribed ? "subscribed" : "not subscribed");
  }
  atvvStreamUsesTestAudio = microphoneTestAudioEnabled;
  if (!atvvStreamUsesTestAudio && !startRealMicrophoneCapture()) {
    Serial.println("ATVV AUDIO_START not sent: real I2S microphone unavailable");
    return false;
  }
  // The test phrase is 8kHz ADPCM baked into flash, so a test stream forces
  // 8kHz framing regardless of what was negotiated - otherwise it would be
  // announced as 16kHz and decoded at twice its real rate.
  if (atvvStreamUsesTestAudio) {
    atvvActiveCodec = ATVV_CODEC_ADPCM_8KHZ;
    atvvFrameBytes = ATVV_AUDIO_FRAME_BYTES;
    atvvFrameIntervalMs = ATVV_AUDIO_FRAME_INTERVAL_MS;
  }
  uint8_t packet[] = {
    ATVV_AUDIO_START, reason, atvvActiveCodec, streamId
  };
  if (!atvvNotifyControlPacket(packet, sizeof(packet))) {
    if (!atvvStreamUsesTestAudio) stopRealMicrophoneCapture();
    return false;
  }
  atvvStreamId = streamId;
  microphoneUnderrunCount = 0;
  atvvAudioFrameNumber = 0;
  // Cleared here, at the start of the stream, rather than only where the
  // summary is printed. A stream that ended by any other path used to carry
  // its drops into the next one, which is how a log could report "376 of 189
  // frames refused" - more drops than frames existed - and how one bad stream
  // condemned the link on contaminated evidence.
  atvvFramesDroppedThisStream = 0;
  atvvNotifyFailures = 0;
  atvvTestAudioOffset = 0;
  atvvTestAudioFinished = false;
  atvvAudioStartedMs = millis();
  atvvNextAudioFrameMs = atvvAudioStartedMs;
  atvvAudioStarted = true;
  atvvVoiceState = ATVV_VOICE_STREAMING;
  // Drop to the shortest connection interval for the duration of the stream.
  // Without this the peer's own choice governs, and a slow one starves every
  // audio notify (BLE_HS_ENOMEM). Restored to the responsive profile in
  // atvvStopAudio().
  requestBluetoothConnectionProfileMode(BLE_PROFILE_VOICE);
  int16_t initialPredictor = atvvStreamUsesTestAudio
    ? OPENREMOTE_ATVV_TEST_INITIAL_PREDICTOR : microphoneAdpcmPredictor;
  uint8_t initialStep = atvvStreamUsesTestAudio
    ? OPENREMOTE_ATVV_TEST_INITIAL_STEP_INDEX : microphoneAdpcmStepIndex;
  if (!atvvSendAudioSync(0, initialPredictor, initialStep)) {
    Serial.println("ATVV audio: initial AUDIO_SYNC failed");
  }
  if (atvvStreamUsesTestAudio) {
    Serial.printf("ATVV test phrase: streaming %u bytes (%u frames, %.2f s)\n",
                  (unsigned)OPENREMOTE_ATVV_TEST_AUDIO_BYTES,
                  (unsigned)(OPENREMOTE_ATVV_TEST_AUDIO_BYTES /
                             ATVV_AUDIO_FRAME_BYTES),
                  OPENREMOTE_ATVV_TEST_PCM_SAMPLES / 8000.0f);
  } else {
    Serial.printf("ATVV microphone: streaming live %s IMA ADPCM\n",
                  atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ ? "16 kHz" : "8 kHz");
  }
  ensureAtvvAudioTask();
  if (atvvAudioTaskHandle) xTaskNotifyGive(atvvAudioTaskHandle);
  return true;
}

bool atvvStopAudio(uint8_t reason) {
  if (!atvvAudioStarted) return false;
  atvvAudioStarted = false;
  uint8_t packet[] = {ATVV_AUDIO_STOP, reason};
  bool sent = atvvNotifyControlPacket(packet, sizeof(packet));
  if (!atvvStreamUsesTestAudio) {
    // Frames the controller refused are reported separately. Counting them as
    // "sent" is how a stream that delivered nothing at all still looked
    // healthy in the log.
    Serial.printf("ATVV microphone: %lu frame(s) sent, %lu capture underrun(s), "
                  "%lu frame(s) DROPPED by the BLE stack%s\n",
                  (unsigned long)atvvAudioFrameNumber,
                  (unsigned long)microphoneUnderrunCount,
                  (unsigned long)atvvFramesDroppedThisStream,
                  atvvFramesDroppedThisStream ? " - the host heard less than this claims" : "");
    if (atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ) {
      bool streamWasBad = atvvFramesDroppedThisStream > 20 &&
                          atvvFramesDroppedThisStream > (atvvAudioFrameNumber / 4);
      if (streamWasBad) {
        if (atvv16kConsecutiveFailures < 255) atvv16kConsecutiveFailures++;
        bleBondStateSavePending = true;
        if (atvv16kConsecutiveFailures >= ATVV_16K_FAILURES_BEFORE_FALLBACK) {
          Serial.printf("ATVV: %u 16kHz streams in a row were mostly refused - "
                        "this link cannot hold 16kHz. Falling back to 8kHz from "
                        "the next session.\n",
                        (unsigned)atvv16kConsecutiveFailures);
        } else {
          Serial.printf("ATVV: %lu of %lu frames refused at 16kHz (%u of %u bad "
                        "streams in a row). Staying on 16kHz - a clean stream "
                        "clears this.\n",
                        (unsigned long)atvvFramesDroppedThisStream,
                        (unsigned long)atvvAudioFrameNumber,
                        (unsigned)atvv16kConsecutiveFailures,
                        (unsigned)ATVV_16K_FAILURES_BEFORE_FALLBACK);
        }
      } else if (atvv16kConsecutiveFailures) {
        Serial.printf("ATVV: clean 16kHz stream - clearing %u earlier "
                      "failure(s)\n", (unsigned)atvv16kConsecutiveFailures);
        atvv16kConsecutiveFailures = 0;
        bleBondStateSavePending = true;
      }
    }
    atvvFramesDroppedThisStream = 0;
    stopRealMicrophoneCapture();
  }
  // Hand the radio back its normal cadence. The voice profile's 7.5-15ms
  // interval with zero latency is deliberately expensive, and holding it after
  // the stream ends would cost battery for nothing.
  requestBluetoothConnectionProfileMode(BLE_PROFILE_RESPONSIVE);
  return sent;
}

static void atvvSendAudioFrame() {
  if (!atvvAudioStarted || !atvvRx || !atvvRxCccd ||
      !atvvRxCccd->getNotifications()) return;
  uint8_t frame[ATVV_MAX_FRAME_BYTES] = {0};
  const size_t frameLen = atvvFrameBytes;
  bool switchToSilence = false;
  if (atvvStreamUsesTestAudio) {
    if (!atvvTestAudioFinished &&
        atvvTestAudioOffset < OPENREMOTE_ATVV_TEST_AUDIO_BYTES) {
      memcpy_P(frame, OPENREMOTE_ATVV_TEST_AUDIO + atvvTestAudioOffset,
               frameLen);
    } else if (!atvvTestAudioFinished) {
      switchToSilence = true;
    }
  } else if (!readRealMicrophoneAdpcmFrame(frame)) {
    // Deliberately send NOTHING rather than encoded silence. Silence is real
    // audio content to a speech recogniser: injecting it mid-sentence is
    // indistinguishable from the user going quiet, and endpointing closes the
    // microphone. Skipping the frame leaves a brief hole in the stream
    // instead, which the decoder rides out. With the 120ms capture buffer
    // above this should now be rare - the counter says how rare.
    microphoneUnderrunCount++;
    return;
  }
  if (switchToSilence) {
    if (!atvvSendAudioSync(static_cast<uint16_t>(atvvAudioFrameNumber), 0, 0)) {
      Serial.println("ATVV test phrase: silence AUDIO_SYNC failed");
    }
    atvvTestAudioFinished = true;
    Serial.println("ATVV test phrase: complete; sending silence until release");
  }
  if (atvvNotifyMutex &&
      xSemaphoreTake(atvvNotifyMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
  if (!atvvAudioStarted) {
    if (atvvNotifyMutex) xSemaphoreGive(atvvNotifyMutex);
    return;
  }
  atvvRx->setValue(frame, frameLen);
  atvvRx->notify();
  if (atvvNotifyMutex) xSemaphoreGive(atvvNotifyMutex);
  // A frame the controller could not take is gone; there is no retry that
  // would help, because the next one is already due. Counting them keeps the
  // "N frames sent" summary honest rather than reporting frames that only ever
  // reached the mbuf allocator.
  if (atvvNotifyFailures) {
    atvvFramesDroppedThisStream += atvvNotifyFailures;
    atvvNotifyFailures = 0;
  }
  if (atvvStreamUsesTestAudio && !atvvTestAudioFinished) {
    atvvTestAudioOffset += frameLen;
  }
  atvvAudioFrameNumber++;
}

static void atvvAudioTask(void *parameter) {
  Serial.printf("ATVV audio worker: core %d, priority %u\n",
                xPortGetCoreID(), (unsigned)uxTaskPriorityGet(nullptr));
  for (;;) {
    if (!atvvAudioStarted || !bleConnected || bleSuspended) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
      continue;
    }
    unsigned long now = millis();
    if ((int32_t)(now - atvvNextAudioFrameMs) >= 0) {
      atvvSendAudioFrame();
      // Advance the schedule from the previous deadline, not from "now".
      // Using millis() after the work made the real period 5ms PLUS however
      // long the I2S read and BLE notify took, so the remote emitted audio
      // slower than real time while the microphone kept filling at a fixed
      // rate - the capture buffer overran and speech arrived with chunks
      // missing. Deadline-based scheduling keeps the average exact.
      atvvNextAudioFrameMs += atvvFrameIntervalMs;
      // If something stalled long enough that several frames are already due,
      // do not try to burst-send them: that is what floods the BLE buffers.
      // Give up the lost time instead and resynchronise on the current frame.
      if ((int32_t)(millis() - atvvNextAudioFrameMs) > (int32_t)(atvvFrameIntervalMs * 4)) {
        atvvNextAudioFrameMs = millis() + atvvFrameIntervalMs;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

static void ensureAtvvAudioTask() {
  if (!atvvNotifyMutex) atvvNotifyMutex = xSemaphoreCreateMutex();
  if (atvvAudioTaskHandle) return;
  BaseType_t created = xTaskCreatePinnedToCore(
    atvvAudioTask, "openremote_atvv", 4096, nullptr, 2,
    &atvvAudioTaskHandle, 0);
  if (created != pdPASS) {
    atvvAudioTaskHandle = nullptr;
    Serial.println("ATVV audio worker: could not start");
  }
}

void resetAtvvVoiceSession(bool clearHostEvents) {
  atvvVoiceState = ATVV_VOICE_IDLE;
  if (clearHostEvents) {
    atvvMicOpenPending = false;
    atvvMicClosePending = false;
    atvvCapsRequestPending = false;
  }
  atvvAudioStarted = false;
  atvvVoiceReleasePending = false;
  atvvSearchRequestedMs = 0;
  atvvStopAfterMs = 0;
  atvvAudioStartedMs = 0;
  atvvNextAudioFrameMs = 0;
  atvvStreamId = 0;
}
