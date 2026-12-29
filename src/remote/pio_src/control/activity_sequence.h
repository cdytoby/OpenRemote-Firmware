#pragma once

#include <Arduino.h>

#include "model/activity.h"

// Room for the steps of two activities, and for leave steps kept from before.
static const uint8_t MAX_QUEUED_STEPS = 4 * MAX_ACTIVITY_STEPS;

// The steps being sent. Those of an activity being left come first; the steps of
// the activity being entered, or of a macro, start at queuedLeaveEnd.
extern bool activitySequenceActive;
extern ActivityStep *queuedSteps;
extern uint8_t queuedStepCount;
extern uint8_t queuedLeaveEnd;
extern uint8_t nextQueuedStep;
extern unsigned long activitySequenceNextMs;
extern uint32_t activitySequencePoweredOnMask;
extern uint32_t activitySequenceNetworkTicket;

void serviceActivitySequence(unsigned long now);
// Queues the leave sequence of one activity and the enter sequence of another; -1
// for none. serviceActivitySequence() sends them. Changing the page is up to the caller.
void queueActivitySequences(int8_t leftActivity, int8_t enteredActivity);
void activateMacro(uint8_t index);
