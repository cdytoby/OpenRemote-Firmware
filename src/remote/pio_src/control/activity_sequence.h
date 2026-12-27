#pragma once

#include <Arduino.h>

extern bool activitySequenceActive;
extern uint8_t activitySequenceActivity;
extern int8_t activitySequenceMacro;
extern uint8_t activitySequenceStep;
extern unsigned long activitySequenceNextMs;
extern uint32_t activitySequencePoweredOnMask;

void serviceActivitySequence(unsigned long now);
void activateMacro(uint8_t index);
