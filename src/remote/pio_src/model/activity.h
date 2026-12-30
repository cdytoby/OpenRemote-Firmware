#pragma once

#include <Arduino.h>

#include "input/physical_buttons.h"
#include "model/physical_binding.h"

static const uint8_t MAX_RUNTIME_ACTIVITIES = 12;
static const uint8_t MAX_ACTIVITY_STEPS = 48;

struct ActivityStep {
  enum Kind : uint8_t { COMMAND, DELAY } kind;
  uint8_t deviceIndex;
  uint8_t commandIndex;
  uint32_t delayMs;
  bool delayWhenDevicePoweredOn;
};

struct Activity {
  char id[48];
  char name[32];
  char *iconPath;
  char themePath[72];
  uint16_t accent;
  uint32_t deviceMask;
  bool autoStart;        // see findAutoStartActivity()
  bool needsBluetooth;   // see findActivityConnections()
  bool needsWifi;        // the same for Home Assistant, MQTT and Homebridge
  uint8_t boxMode;
  ActivityStep steps[MAX_ACTIVITY_STEPS];   // sent on entering it
  uint8_t stepCount;
  ActivityStep leaveSteps[MAX_ACTIVITY_STEPS];   // and on leaving it
  uint8_t leaveStepCount;
  PhysicalBinding physicalBindings[PHYSICAL_BUTTON_COUNT];
};
