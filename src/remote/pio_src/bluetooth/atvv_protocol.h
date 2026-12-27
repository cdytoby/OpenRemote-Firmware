#pragma once

#include <Arduino.h>

static const char *const ATVV_SERVICE_UUID = "AB5E0001-5A21-4F05-BC7D-AF01F617B664";
static const char *const ATVV_TX_UUID = "AB5E0002-5A21-4F05-BC7D-AF01F617B664";
static const char *const ATVV_RX_UUID = "AB5E0003-5A21-4F05-BC7D-AF01F617B664";
static const char *const ATVV_CTL_UUID = "AB5E0004-5A21-4F05-BC7D-AF01F617B664";
static const uint8_t ATVV_AUDIO_STOP = 0x00;
static const uint8_t ATVV_AUDIO_START = 0x04;
static const uint8_t ATVV_START_SEARCH = 0x08;
static const uint8_t ATVV_GET_CAPS = 0x0A;
static const uint8_t ATVV_MIC_OPEN = 0x0C;
static const uint8_t ATVV_MIC_CLOSE = 0x0D;
#define OPENREMOTE_ATVV_DEBUG 1
static const uint32_t ATVV_SEARCH_TIMEOUT_MS = 5000UL;
static const uint16_t ATVV_RELEASE_SETTLE_MS = 40;
static const uint32_t ATVV_AUDIO_TIMEOUT_MS = 15000UL;
static const uint32_t ATVV_HELD_AUDIO_TIMEOUT_MS = 120000UL;
static const uint8_t ATVV_CODEC_ADPCM_8KHZ = 0x01;

// Google ATVV 1.0: 0x02 is ADPCM 16kHz/16-bit, 0x03 advertises both. The
// microphone already samples at 16kHz, so 8kHz was discarding half the
// captured bandwidth - and the half containing the fricatives a recogniser
// needs most.
static const uint8_t ATVV_CODEC_ADPCM_16KHZ = 0x02;

// 160-byte frames at 20ms, per the spec's preferred framing: 320 nibbles =
// 320 samples = 20ms at 16kHz, i.e. 64 kbit/s. That is also FEWER, larger
// notifications than the old 20-byte/5ms framing (50/s against 200/s), which
// should ease the mbuf pressure behind the occasional BLE_HS_ENOMEM.
static const size_t ATVV_FRAME_BYTES_16K = 160;
static const uint8_t ATVV_INTERACTION_ON_REQUEST = 0x00;
static const uint8_t ATVV_INTERACTION_HOLD_TO_TALK = 0x03;
static const uint8_t ATVV_AUDIO_START_MIC_OPEN = 0x00;
static const uint8_t ATVV_AUDIO_START_HTT = 0x03;
static const uint8_t ATVV_AUDIO_STOP_MIC_CLOSE = 0x00;
static const uint8_t ATVV_AUDIO_STOP_BUTTON_RELEASE = 0x02;
static const uint8_t ATVV_AUDIO_STOP_NEW_STREAM = 0x04;
static const uint8_t ATVV_AUDIO_STOP_TIMEOUT = 0x08;
static const uint8_t ATVV_AUDIO_STOP_OTHER = 0x80;

// The 8kHz fallback framing. Kept as the maximum for buffer sizing.
static const size_t ATVV_AUDIO_FRAME_BYTES = 20;
static const uint16_t ATVV_AUDIO_FRAME_INTERVAL_MS = 5;
static const size_t ATVV_MAX_FRAME_BYTES = ATVV_FRAME_BYTES_16K;

// How long GET_CAPS may wait for the MTU/DLE exchange before being
// answered anyway. Better a stale format than no reply at all.
static const uint32_t ATVV_CAPS_HOLD_MAX_MS = 1500;

// How many 16kHz streams in a row were mostly refused by the controller.
//
// A single bad stream means nothing: a reconnect can transiently settle on a
// fast interval and recover by itself, and on hardware six of seven streams
// were clean while the odd one out tripped a one-shot verdict and dropped a
// working link to 8kHz for good. Only a sustained run counts, and any clean
// stream resets it - 16kHz is the better rate and is kept unless the link
// really cannot hold it.
//
// Stored under a new key so the flag written by 3.55 on contaminated counts is
// simply not read any more, and an upgrade starts back at 16kHz.
static const uint8_t ATVV_16K_FAILURES_BEFORE_FALLBACK = 3;

extern bool atvvFormatUsable;
extern uint8_t atvvActiveCodec;
extern size_t atvvFrameBytes;
extern uint16_t atvvFrameIntervalMs;
extern unsigned long atvvCapsHoldUntilMs;
extern uint8_t atvv16kConsecutiveFailures;
extern volatile bool atvvCapsSeenThisConnection;
extern volatile uint16_t atvvHostSpecVersion;
extern volatile uint8_t atvvHostInteractionModels;
extern volatile uint16_t atvvHostCodecs;
extern uint8_t atvvInteractionModel;
extern uint8_t atvvRememberedInteractionModel;

const char *atvvOpcodeName(uint8_t opcode, bool fromHost);
bool atvvNotifyControlPacket(const uint8_t *packet, size_t length);
bool atvvNotifyControl(uint8_t opcode);
bool atvvSendAudioSync(uint16_t frameNumber, int16_t predictor,
                       uint8_t stepIndex);
void atvvChooseStreamFormat();
bool atvvSendCapabilities();
