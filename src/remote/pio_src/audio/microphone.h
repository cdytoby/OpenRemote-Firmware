#pragma once

#include <Arduino.h>

extern bool realMicrophoneActive;
extern volatile bool microphoneStopPending;
extern int16_t microphoneAdpcmPredictor;
extern int8_t microphoneAdpcmStepIndex;
extern uint32_t microphoneUnderrunCount;

bool startRealMicrophoneCapture();
void stopRealMicrophoneCapture();
bool readRealMicrophoneAdpcmFrame(uint8_t *frame);
