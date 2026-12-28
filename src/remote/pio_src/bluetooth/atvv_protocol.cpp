#include "bluetooth/atvv_protocol.h"

#include <Arduino.h>

#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"

static const uint8_t ATVV_AUDIO_SYNC = 0x0A;
static const uint8_t ATVV_CAPS_RESP = 0x0B;
static const uint8_t ATVV_CODEC_BOTH = 0x03;
static const uint16_t ATVV_FRAME_INTERVAL_16K_MS = 20;

// 8kHz ADPCM is 4000 bytes/second: 80 bytes is 20ms of audio, 40 bytes is
// 10ms. Both need an MTU above the 23 byte default (payload = MTU - 3).
static const size_t ATVV_FRAME_BYTES_8K_20MS = 80;
static const size_t ATVV_FRAME_BYTES_8K_10MS = 40;

// False when the negotiated MTU cannot carry audio at a rate the BLE stack can
// actually sustain.
bool atvvFormatUsable = true;

// Chosen per stream from what the host advertises and the negotiated MTU.
uint8_t atvvActiveCodec = ATVV_CODEC_ADPCM_8KHZ;
size_t atvvFrameBytes = ATVV_AUDIO_FRAME_BYTES;
uint16_t atvvFrameIntervalMs = ATVV_AUDIO_FRAME_INTERVAL_MS;

unsigned long atvvCapsHoldUntilMs = 0;
uint8_t atvv16kConsecutiveFailures = 0;

// Whether the host asked for our capabilities on *this* connection. A warm
// reconnect that skips GET_CAPS is the case that used to silently downgrade
// the interaction model, so it is worth stating outright in the log.
volatile bool atvvCapsSeenThisConnection = false;
volatile uint16_t atvvHostSpecVersion = 0x0004;
volatile uint8_t atvvHostInteractionModels = ATVV_INTERACTION_ON_REQUEST;
volatile uint16_t atvvHostCodecs = 0;   // GET_CAPS bytes 3-4, logged verbatim
uint8_t atvvInteractionModel = ATVV_INTERACTION_ON_REQUEST;

// The last interaction model the host actually negotiated with us, kept across
// reconnects and reboots.
//
// The two models behave completely differently at the microphone. Under
// hold-to-talk the remote starts the stream itself; under on-request it sends
// START_SEARCH and then waits for the host to send MIC_OPEN before any audio
// moves. onConnect() used to reset this to on-request on *every* connection,
// and only a GET_CAPS from the host could put it back. A host that skips
// GET_CAPS on a warm reconnect - it is already bonded and knows our
// capabilities - therefore left the remote waiting for a MIC_OPEN that was
// never coming. Buttons kept working throughout, because they are plain HID,
// which is exactly how it was reported: reconnects fine, no audio.
// (Note that atvvHostCodecs was never reset this way; the model was the odd
// one out.)
uint8_t atvvRememberedInteractionModel = ATVV_INTERACTION_ON_REQUEST;

// 0x0A means two different things depending on which way the packet is going:
// AUDIO_SYNC when the remote sends it, GET_CAPS when the host does. Naming it
// without knowing the direction made every outgoing AUDIO_SYNC print as
// "GET_CAPS", which repeatedly read as though the host were talking to us when
// it was not - and sent this investigation the wrong way more than once.
const char *atvvOpcodeName(uint8_t opcode, bool fromHost) {
  switch (opcode) {
    case ATVV_AUDIO_STOP: return "AUDIO_STOP";
    case ATVV_AUDIO_START: return "AUDIO_START";
    case ATVV_START_SEARCH: return "START_SEARCH";
    case ATVV_GET_CAPS: return fromHost ? "GET_CAPS" : "AUDIO_SYNC";
    case ATVV_CAPS_RESP: return "CAPS_RESP";
    case ATVV_MIC_OPEN: return "MIC_OPEN";
    case ATVV_MIC_CLOSE: return "MIC_CLOSE";
    default: return "UNKNOWN";
  }
}

bool atvvNotifyControlPacket(const uint8_t *packet, size_t length) {
  if (!packet || !length) return false;
  if (!bleConnected || !atvvCtl || !atvvCtlCccd) return false;
  atvvCtlSubscribed = atvvCtlCccd->getNotifications();
  if (!atvvCtlSubscribed) {
#if OPENREMOTE_ATVV_DEBUG
    Serial.printf("ATVV CTL %s not sent: Chromecast has not subscribed\n",
                  atvvOpcodeName(packet[0], false));
#endif
    return false;
  }
  if (atvvNotifyMutex &&
      xSemaphoreTake(atvvNotifyMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    Serial.println("ATVV CTL not sent: notification worker busy");
    return false;
  }
  atvvCtl->setValue((uint8_t *)packet, length);
  atvvCtl->notify();
  if (atvvNotifyMutex) xSemaphoreGive(atvvNotifyMutex);
#if OPENREMOTE_ATVV_DEBUG
  Serial.print("ATVV CTL notify:");
  for (size_t i = 0; i < length; i++) Serial.printf(" %02X", packet[i]);
  Serial.printf("  %s\n", atvvOpcodeName(packet[0], false));
#endif
  return true;
}

bool atvvNotifyControl(uint8_t opcode) {
  return atvvNotifyControlPacket(&opcode, 1);
}

bool atvvSendAudioSync(uint16_t frameNumber, int16_t predictor,
                       uint8_t stepIndex) {
  uint16_t predictorBits = static_cast<uint16_t>(predictor);
  uint8_t packet[] = {
    ATVV_AUDIO_SYNC,
    atvvActiveCodec,
    static_cast<uint8_t>(frameNumber >> 8),
    static_cast<uint8_t>(frameNumber & 0xFF),
    static_cast<uint8_t>(predictorBits >> 8),
    static_cast<uint8_t>(predictorBits & 0xFF),
    stepIndex
  };
  return atvvNotifyControlPacket(packet, sizeof(packet));
}

// Decides the stream format for the next session and reports our capabilities.
//
// 16kHz needs three things to line up: the host must advertise codec 0x02 (or
// 0x03 for both), the spec version must be 1.0, and the negotiated ATT MTU
// must be able to carry a 160-byte notification (160 + 3 bytes of ATT header).
// If any of those fails this stays on 8kHz, which is the spec's own documented
// bandwidth fallback - a wrong guess here costs silence, not just quality.
void atvvChooseStreamFormat() {
  uint16_t mtu = 0;
  if (bleServer) mtu = bleServer->getPeerMTU(bleServer->getConnId());
  bool hostWants16k = (atvvHostCodecs & ATVV_CODEC_ADPCM_16KHZ) != 0;
  bool mtuFits = mtu >= (ATVV_FRAME_BYTES_16K + 3);
  // A 160 byte frame every 20ms is only deliverable if it also fits in one
  // link-layer packet. Without DLE it becomes ~7 packets, transmission falls
  // behind production, and the mbuf pool drains - which on hardware showed up
  // as a correctly negotiated 16kHz format whose every notify still failed
  // with BLE_HS_ENOMEM. 8kHz at 4000 bytes/second fits either way.
  bool dleOk = bleDataLenExtended;
  // 16kHz is 8000 bytes a second. A slow connection interval cannot drain that
  // whatever the MTU says, and the symptom is not a clean failure - it is
  // every notification refused with BLE_HS_ENOMEM while the negotiated format
  // looks perfect in the log. 0 means the peer has not reported an interval;
  // that is treated as acceptable rather than blocking 16kHz on silence.
  float intervalMs = bleConnIntervalUnits * 1.25f;
  bool intervalOk = bleConnIntervalUnits == 0 || intervalMs <= 30.0f;
  // A peer that has already failed to carry 16kHz is not asked to try again.
  bool peerCarries16k =
    atvv16kConsecutiveFailures < ATVV_16K_FAILURES_BEFORE_FALLBACK;

  if (hostWants16k && mtuFits && dleOk && intervalOk && peerCarries16k &&
      atvvHostSpecVersion >= 0x0100) {
    atvvActiveCodec = ATVV_CODEC_ADPCM_16KHZ;
    atvvFrameBytes = ATVV_FRAME_BYTES_16K;
    atvvFrameIntervalMs = ATVV_FRAME_INTERVAL_16K_MS;
  } else {
    atvvActiveCodec = ATVV_CODEC_ADPCM_8KHZ;
    // Frame size follows the MTU instead of being fixed at 20 bytes.
    //
    // 8kHz ADPCM is 4000 bytes a second, so a 20 byte frame means one
    // notification every 5ms - 200 a second. NimBLE's mbuf pool cannot sustain
    // that, and on hardware every single notify came back
    // ble_gatts_notify_custom rc=6 (BLE_HS_ENOMEM): the link was up, the
    // buttons worked, and not one audio frame reached the TV. Targeting 20ms
    // of audio per frame (80 bytes) drops that to 50 notifications a second,
    // matching the interval ATVV asks for at 16kHz.
    size_t payload = mtu > 3 ? (size_t)(mtu - 3) : 0;
    if (payload >= ATVV_FRAME_BYTES_8K_20MS) {
      atvvFrameBytes = ATVV_FRAME_BYTES_8K_20MS;
      atvvFrameIntervalMs = 20;
    } else if (payload >= ATVV_FRAME_BYTES_8K_10MS) {
      atvvFrameBytes = ATVV_FRAME_BYTES_8K_10MS;
      atvvFrameIntervalMs = 10;
    } else {
      atvvFrameBytes = ATVV_AUDIO_FRAME_BYTES;
      atvvFrameIntervalMs = ATVV_AUDIO_FRAME_INTERVAL_MS;
    }
  }

  // An un-negotiated 23 byte MTU cannot carry this stream at any sane rate.
  // Recording it lets atvvStartAudio() refuse with one clear line instead of
  // emitting 200 failing notifications a second.
  atvvFormatUsable = atvvFrameIntervalMs >= 10;

  Serial.printf("ATVV format: %s, %u byte frames every %ums = %u notif/s "
                "(host codecs=0x%04X, MTU=%u, interval=%.2fms%s%s)\n",
                atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ ? "ADPCM 16kHz" : "ADPCM 8kHz",
                (unsigned)atvvFrameBytes, (unsigned)atvvFrameIntervalMs,
                (unsigned)(1000U / (atvvFrameIntervalMs ? atvvFrameIntervalMs : 1)),
                atvvHostCodecs, (unsigned)mtu, intervalMs,
                (hostWants16k && !mtuFits) ? " - 16kHz declined, MTU too small"
                  : ((hostWants16k && !dleOk) ? " - 16kHz declined, no data length extension"
                  : ((hostWants16k && !intervalOk) ? " - 16kHz declined, connection interval too slow"
                  : ((hostWants16k && !peerCarries16k) ? " - 16kHz declined, this peer could not carry it before" : ""))),
                atvvFormatUsable ? "" : " - UNUSABLE, MTU never negotiated");
}

bool atvvSendCapabilities() {
  uint16_t version = atvvHostSpecVersion >= 0x0100 ? 0x0100 : 0x0004;
  uint8_t model = atvvHostInteractionModels == ATVV_INTERACTION_HOLD_TO_TALK
    ? ATVV_INTERACTION_HOLD_TO_TALK
    : ATVV_INTERACTION_ON_REQUEST;
  atvvChooseStreamFormat();
  // Advertise both rates when the host offered both, so it knows 8kHz remains
  // available as a fallback rather than believing 16kHz is all we can do.
  uint8_t advertisedCodec = atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ
    ? ATVV_CODEC_BOTH : ATVV_CODEC_ADPCM_8KHZ;
  uint8_t packet[] = {
    ATVV_CAPS_RESP,
    (uint8_t)(version >> 8), (uint8_t)(version & 0xFF),
    advertisedCodec,
    model,
    (uint8_t)(atvvFrameBytes >> 8), (uint8_t)(atvvFrameBytes & 0xFF),
    0x00,
    0x00
  };
  if (!atvvNotifyControlPacket(packet, sizeof(packet))) return false;
  atvvInteractionModel = model;
  if (atvvRememberedInteractionModel != model) {
    atvvRememberedInteractionModel = model;
    bleBondStateSavePending = true;
  }
  Serial.printf("ATVV capabilities COMMITTED: version=%u.%u model=%s codec=0x%02X frame=%u\n",
                version >> 8, version & 0xFF,
                model == ATVV_INTERACTION_HOLD_TO_TALK ? "hold-to-talk" : "on-request",
                advertisedCodec, (unsigned)atvvFrameBytes);
  return true;
}
