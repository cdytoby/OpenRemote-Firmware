#pragma once

#include <Arduino.h>

enum AtvvVoiceState : uint8_t {
  ATVV_VOICE_IDLE,
  ATVV_VOICE_SEARCH_REQUESTED,
  ATVV_VOICE_STREAMING
};

extern SemaphoreHandle_t atvvNotifyMutex;
extern AtvvVoiceState atvvVoiceState;
extern volatile bool atvvMicOpenPending;
extern volatile bool atvvMicClosePending;
extern volatile uint8_t atvvMicCloseStreamId;
extern volatile bool atvvCapsRequestPending;
extern volatile uint32_t atvvNotifyFailures;
extern volatile bool atvvAudioStarted;
extern bool atvvVoiceReleasePending;
extern uint8_t atvvStreamId;
extern uint8_t atvvNextStreamId;
extern unsigned long atvvSearchRequestedMs;
extern unsigned long atvvStopAfterMs;
extern unsigned long atvvAudioStartedMs;

bool atvvStartAudio(uint8_t reason, uint8_t streamId);
bool atvvStopAudio(uint8_t reason);
void resetAtvvVoiceSession(bool clearHostEvents = false);
