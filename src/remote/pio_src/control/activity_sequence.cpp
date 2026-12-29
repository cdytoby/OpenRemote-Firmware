#include "control/activity_sequence.h"

#include <Arduino.h>

#include "control/command_dispatch.h"
#include "control/held_commands.h"
#include "model/activity.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/runtime_storage.h"
#include "power/display_sleep.h"

bool activitySequenceActive = false;
uint8_t activitySequenceActivity = 0;
int8_t activitySequenceMacro = -1;
uint8_t activitySequenceStep = 0;
unsigned long activitySequenceNextMs = 0;
uint32_t activitySequencePoweredOnMask = 0;

void serviceActivitySequence(unsigned long now) {
  if (!activitySequenceActive || (int32_t)(now - activitySequenceNextMs) < 0) return;
  ActivityStep *steps = nullptr;
  uint8_t stepCount = 0;
  const char *sequenceName = "Sequence";
  if (activitySequenceMacro >= 0) {
    if (activitySequenceMacro >= MACRO_COUNT) {
      activitySequenceActive = false;
      return;
    }
    Macro &macro = macros[activitySequenceMacro];
    steps = macro.steps;
    stepCount = macro.stepCount;
    sequenceName = macro.name;
  } else {
    if (activitySequenceActivity >= ACTIVITY_COUNT) {
      activitySequenceActive = false;
      return;
    }
    Activity &activity = activities[activitySequenceActivity];
    steps = activity.steps;
    stepCount = activity.stepCount;
    sequenceName = activity.name;
  }
  if (activitySequenceStep >= stepCount) {
    activitySequenceActive = false;
    Serial.printf("Runtime sequence complete: %s\n", sequenceName);
    return;
  }

  ActivityStep &step = steps[activitySequenceStep++];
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
    // Standalone macros transmit power commands without owning smart-power state.
    int8_t desiredPower = activitySequenceMacro < 0
      ? activityPowerTarget(device, step.commandIndex) : -1;
    RuntimeCommandResult result =
      transmitRuntimeCommand(&device.commands[step.commandIndex], desiredPower);
    if (result == RUNTIME_COMMAND_SENT && desiredPower == 1 && step.deviceIndex < DEVICE_COUNT) {
      activitySequencePoweredOnMask |= (1UL << step.deviceIndex);
    }
  }
  activitySequenceNextMs = millis() + 120UL;
}

void startActivitySequence(uint8_t index) {
  if (index >= ACTIVITY_COUNT) return;
  activitySequenceMacro = -1;
  activitySequenceActivity = index;
  activitySequenceStep = 0;
  activitySequenceNextMs = millis();
  activitySequencePoweredOnMask = 0;
  activitySequenceActive = activities[index].stepCount > 0;
  serviceActivitySequence(millis());
}

void activateMacro(uint8_t index) {
  if (index >= MACRO_COUNT) return;
  Macro &macro = macros[index];
  Serial.printf("Activate macro: %s (%u steps)\n", macro.name, macro.stepCount);
  endHeldIrCommand();
  activitySequenceMacro = (int8_t)index;
  activitySequenceStep = 0;
  activitySequenceNextMs = millis();
  activitySequencePoweredOnMask = 0;
  activitySequenceActive = macro.stepCount > 0;
  lastWakeMs = millis();
  serviceActivitySequence(millis());
}
