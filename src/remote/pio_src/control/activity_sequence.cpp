#include "control/activity_sequence.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_stack.h"
#include "control/command_dispatch.h"
#include "control/held_commands.h"
#include "integrations/network_commands.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/runtime_storage.h"
#include "power/display_sleep.h"

bool activitySequenceActive = false;
ActivityStep *queuedSteps = nullptr;
uint8_t queuedStepCount = 0;
uint8_t queuedLeaveEnd = 0;
uint8_t nextQueuedStep = 0;
unsigned long activitySequenceNextMs = 0;
uint32_t activitySequencePoweredOnMask = 0;
// The last command of this sequence that went over Wi-Fi.
uint32_t activitySequenceNetworkTicket = 0;

void serviceActivitySequence(unsigned long now) {
  if (!activitySequenceActive || (int32_t)(now - activitySequenceNextMs) < 0) return;
  // The next step, or its delay, starts once this one is sent.
  if (networkCommandPending(activitySequenceNetworkTicket)) return;
  if (queuedLeaveEnd && nextQueuedStep >= queuedLeaveEnd) {
    // Only the activity that was left may have needed Bluetooth.
    queuedLeaveEnd = 0;
    applyBluetoothState();
  }
  if (nextQueuedStep >= queuedStepCount) {
    activitySequenceActive = false;
    Serial.println("Runtime sequence complete");
    return;
  }

  ActivityStep &step = queuedSteps[nextQueuedStep++];
  if (step.kind == ActivityStep::DELAY) {
    bool shouldWait = !step.delayWhenDevicePoweredOn ||
      (step.deviceIndex < DEVICE_COUNT &&
       (activitySequencePoweredOnMask & (1UL << step.deviceIndex)) != 0);
    if (shouldWait) {
      Serial.printf("Activity delay: %u ms%s\n", step.delayMs,
                    step.delayWhenDevicePoweredOn ? " after device power-on" : "");
      activitySequenceNextMs = now + step.delayMs;
    } else {
      Serial.println("Activity delay skipped: device was already on");
      activitySequenceNextMs = now;
    }
    return;
  }
  if (step.deviceIndex < DEVICE_COUNT &&
      step.commandIndex < devices[step.deviceIndex].commandCount) {
    Device &device = devices[step.deviceIndex];
    RuntimePowerRole role = runtimePowerRole(device, step.commandIndex);
    RuntimeCommandResult result = transmitRuntimeCommand(&device.commands[step.commandIndex],
                                                         &activitySequenceNetworkTicket);
    if (result == RUNTIME_COMMAND_BUSY) {   // one that a button started
      nextQueuedStep--;
      activitySequenceNextMs = now + 50UL;
      return;
    }
    if (result == RUNTIME_COMMAND_SENT &&
        (role == RUNTIME_POWER_ON || role == RUNTIME_POWER_TOGGLE)) {
      activitySequencePoweredOnMask |= (1UL << step.deviceIndex);
    }
  }
  activitySequenceNextMs = millis() + 120UL;
}

static void queueSteps(const ActivityStep *steps, uint8_t stepCount) {
  for (uint8_t i = 0; i < stepCount; i++) {
    if (queuedStepCount >= MAX_QUEUED_STEPS) {
      Serial.println("Runtime sequence: too many steps, the rest is not sent");
      return;
    }
    queuedSteps[queuedStepCount++] = steps[i];
  }
}

static bool stepSends(const ActivityStep &step, DeviceCommand::Kind kind) {
  return step.kind == ActivityStep::COMMAND && step.deviceIndex < DEVICE_COUNT &&
         step.commandIndex < devices[step.deviceIndex].commandCount &&
         devices[step.deviceIndex].commands[step.commandIndex].kind == kind;
}

// Leaves out each "Power Off" of the leave sequence for a device that the steps
// after it turn on. That "Power On" stays: it sends nothing if the device is on.
static void keepSharedDevicesOn() {
  uint32_t turnedOn = 0;
  for (uint8_t i = queuedLeaveEnd; i < queuedStepCount; i++) {
    if (stepSends(queuedSteps[i], DeviceCommand::POWER_ON)) {
      turnedOn |= (1UL << queuedSteps[i].deviceIndex);
    }
  }
  uint8_t kept = 0;
  uint8_t leaveEnd = queuedLeaveEnd;
  for (uint8_t i = 0; i < queuedStepCount; i++) {
    if (i < leaveEnd && stepSends(queuedSteps[i], DeviceCommand::POWER_OFF) &&
        (turnedOn & (1UL << queuedSteps[i].deviceIndex))) {
      queuedLeaveEnd--;
      continue;
    }
    queuedSteps[kept++] = queuedSteps[i];
  }
  queuedStepCount = kept;
}

// Replaces what is being sent, except the rest of a leave sequence: without it,
// a quick change to a third activity would leave devices on.
static void startQueue(const ActivityStep *leaveSteps, uint8_t leaveStepCount,
                       const ActivityStep *steps, uint8_t stepCount) {
  uint8_t unsent = activitySequenceActive && nextQueuedStep < queuedLeaveEnd
    ? queuedLeaveEnd - nextQueuedStep : 0;
  for (uint8_t i = 0; i < unsent; i++) queuedSteps[i] = queuedSteps[nextQueuedStep + i];
  if (!unsent) {
    activitySequenceNextMs = millis();
    activitySequencePoweredOnMask = 0;
    activitySequenceNetworkTicket = 0;
  }
  queuedStepCount = unsent;
  nextQueuedStep = 0;
  queueSteps(leaveSteps, leaveStepCount);
  queuedLeaveEnd = queuedStepCount;
  queueSteps(steps, stepCount);
  keepSharedDevicesOn();
  activitySequenceActive = queuedStepCount > 0;
}

void queueActivitySequences(int8_t leftActivity, int8_t enteredActivity) {
  const Activity *left = leftActivity >= 0 && leftActivity < ACTIVITY_COUNT
    ? &activities[leftActivity] : nullptr;
  const Activity *entered = enteredActivity >= 0 && enteredActivity < ACTIVITY_COUNT
    ? &activities[enteredActivity] : nullptr;
  startQueue(left ? left->leaveSteps : nullptr, left ? left->leaveStepCount : 0,
             entered ? entered->steps : nullptr, entered ? entered->stepCount : 0);
}

void activateMacro(uint8_t index) {
  if (index >= MACRO_COUNT) return;
  Macro &macro = macros[index];
  Serial.printf("Run macro: %s (%u steps)\n", macro.name, macro.stepCount);
  endHeldIrCommand();
  startQueue(nullptr, 0, macro.steps, macro.stepCount);
  lastWakeMs = millis();
  serviceActivitySequence(millis());
}
