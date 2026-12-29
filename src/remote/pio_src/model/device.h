#pragma once

#include <Arduino.h>

#include "input/physical_buttons.h"
#include "model/physical_binding.h"

// Each takes about 66 KB of PSRAM. The device masks have 32 bits.
static const uint8_t MAX_RUNTIME_DEVICES = 24;
static_assert(MAX_RUNTIME_DEVICES <= 32, "the device masks have 32 bits");

// Raised from 50 in 3.26. This is a fixed array inside Device, and devices
// live in PSRAM (ps_malloc, 8MB available), so the cost of a larger ceiling
// is MAX_RUNTIME_DEVICES * (N-50) * sizeof(DeviceCommand) - a few hundred KB at
// most, against 8MB. 50 was turning real remotes away: a full AV receiver
// map hits it exactly, which is what surfaced this. uint16_t because 200
// no longer fits the uint8_t counters this used to share a type with.
static const uint16_t MAX_DEVICE_COMMANDS = 200;

// Commands every device can have besides its own; see loadExtraDeviceCommands().
static const uint8_t DEVICE_COMMAND_CAPACITY = MAX_DEVICE_COMMANDS + 3;

// DeviceCommand.slot for a command its device page's layout leaves off the
// page. Placed slots are 0-254.
static const uint8_t DEVICE_COMMAND_NOT_ON_PAGE = 0xFF;

struct DeviceCommand {
  char label[28];
  char id[48];
  char *iconPath;
  char protocol[16];
  uint32_t address;
  uint32_t command;
  uint16_t frequencyKhz;
  uint16_t *rawTimings;
  uint16_t rawCount;
  uint8_t sonyBits;
  uint16_t hidUsage;
  char homebridgeAccessoryId[72];
  char homebridgeCharacteristic[40];
  char homebridgeStringValue[28];
  float homebridgeValue;
  float homebridgeStep;
  float homebridgeMin;
  float homebridgeMax;
  uint8_t hidReport;
  uint8_t homebridgeOperation;
  uint8_t homebridgeValueType;
  uint8_t slot;
  uint8_t boxMode;
  bool showText;
  bool repeatDefault;
  /*
    Heap strings rather than fixed arrays. MAX_RUNTIME_DEVICES *
    MAX_DEVICE_COMMANDS is 4800 commands, so a 96-byte topic and a 48-byte
    payload inline would cost roughly 600KB of PSRAM to hold nothing at all
    for every IR button. duplicateRuntimeString() returns nullptr for an
    empty value, so only real MQTT commands allocate; clearRuntimeCommands()
    frees them beside iconPath and rawTimings.
  */
  char *mqttTopic;
  char *mqttPayload;
  char *mqttStateTopic;
  char *mqttStateOnValue;
  uint8_t mqttQos;
  bool mqttRetain;
  /* Home Assistant, on the heap for the same reason as the MQTT strings. */
  char *haEntityId;
  char *haService;      // "light.turn_on" - domain and service together
  char *haDataKey;      // optional single extra field, e.g. "brightness_pct"
  char *haStateOnValue; // the state that counts as "on" for this domain
  float haDataValue;
  bool haHasData;
  bool haShowState;     // whether this tile reports the entity's live state
  // POWER_ON and POWER_OFF send the device's own command chosen under Power
  // memory, and only if the device is not already on or off.
  enum Kind : uint8_t { NONE, PARSED, RAW, BLE_HID, HOMEBRIDGE, MQTT,
                        HOMEASSISTANT, POWER_ON, POWER_OFF, LEAVE_ACTIVITY } kind;
};

static const uint8_t MAX_DEVICE_WIDGETS = 6;

struct DeviceWidget {
  uint8_t kind;
  uint8_t slot;
  uint8_t custom;   // index into customWidgets when kind is WIDGET_CUSTOM
  bool slim;        // one grid row instead of two
  bool autoHide;    // media-only: takes no rows while nothing is playing
};

struct Device {
  char name[32];
  char id[48];
  char transport[12];
  char themePath[72];
  DeviceCommand commands[DEVICE_COMMAND_CAPACITY];
  PhysicalBinding physicalBindings[PHYSICAL_BUTTON_COUNT];
  DeviceWidget widgets[MAX_DEVICE_WIDGETS];
  uint8_t widgetCount;
  uint8_t commandCount;
  int16_t powerOnCommandIndex;
  int16_t powerOffCommandIndex;
  bool powerTrackingConfigured;
  bool powerTrackingEnabled;
};
