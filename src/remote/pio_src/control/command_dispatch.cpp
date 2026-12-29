#include "control/command_dispatch.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_hid.h"
#include "control/held_commands.h"
#include "control/power_memory.h"
#include "infrared/ir_transceiver.h"
#include "integrations/home_assistant.h"
#include "integrations/homebridge.h"
#include "integrations/mqtt.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "ui/command_feedback.h"

bool locateRuntimeCommand(DeviceCommand *command, uint8_t &deviceIndex,
                          uint8_t &commandIndex) {
  if (!command) return false;
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    for (uint8_t j = 0; j < devices[i].commandCount; j++) {
      if (command != &devices[i].commands[j]) continue;
      deviceIndex = i;
      commandIndex = j;
      return true;
    }
  }
  return false;
}

bool isPowerMemoryCommand(const DeviceCommand &command) {
  return command.kind == DeviceCommand::POWER_ON || command.kind == DeviceCommand::POWER_OFF;
}

RuntimePowerRole runtimePowerRole(const Device &device, uint8_t commandIndex) {
  if (!device.powerTrackingEnabled) return RUNTIME_POWER_NONE;
  if (device.commands[commandIndex].kind == DeviceCommand::POWER_ON) return RUNTIME_POWER_ON;
  if (device.commands[commandIndex].kind == DeviceCommand::POWER_OFF) return RUNTIME_POWER_OFF;
  bool isOn = device.powerOnCommandIndex >= 0 &&
              commandIndex == (uint8_t)device.powerOnCommandIndex;
  bool isOff = device.powerOffCommandIndex >= 0 &&
               commandIndex == (uint8_t)device.powerOffCommandIndex;
  if (isOn && isOff) return RUNTIME_POWER_TOGGLE;
  if (isOn) return RUNTIME_POWER_ON;
  if (isOff) return RUNTIME_POWER_OFF;
  return RUNTIME_POWER_NONE;
}

RuntimeCommandResult transmitRuntimeCommand(DeviceCommand *command) {
  uint8_t deviceIndex = 0;
  uint8_t commandIndex = 0;
  if (!locateRuntimeCommand(command, deviceIndex, commandIndex)) {
    return command && transmitIrCommand(*command)
      ? RUNTIME_COMMAND_SENT : RUNTIME_COMMAND_FAILED;
  }

  // Only "Power On" and "Power Off" look at the power memory; a device's own
  // power commands are sent like any other.
  if (!isPowerMemoryCommand(*command)) {
    return transmitIrCommand(*command) ? RUNTIME_COMMAND_SENT : RUNTIME_COMMAND_FAILED;
  }
  Device &device = devices[deviceIndex];
  bool on = command->kind == DeviceCommand::POWER_ON;
  if (rememberedDeviceOn(device) == on) {
    Serial.printf("Smart power skipped: %s already %s\n", device.name, on ? "on" : "off");
    return RUNTIME_COMMAND_SKIPPED;
  }
  int16_t chosen = on ? device.powerOnCommandIndex : device.powerOffCommandIndex;
  if (!transmitIrCommand(device.commands[chosen])) return RUNTIME_COMMAND_FAILED;
  rememberDevicePower(device, on);
  return RUNTIME_COMMAND_SENT;
}

bool transmitIrCommand(const DeviceCommand &command) {
  if (command.kind == DeviceCommand::HOMEBRIDGE) {
    return transmitHomebridgeCommand(command);
  }
  if (command.kind == DeviceCommand::MQTT) {
    return transmitMqttCommand(command);
  }
  if (command.kind == DeviceCommand::HOMEASSISTANT) {
    return transmitHomeAssistantCommand(command);
  }
  if (command.kind == DeviceCommand::BLE_HID) {
    if (!bluetoothReadyToSend()) return false;
    if (!command.hidUsage) return false;
    bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
    if (isVoiceSearchCommand(&command)) {
      if (!beginVoiceSearchHold(&command)) return false;
      delay(80);
      endVoiceSearchHold(&command);
      return true;
    }
    flashCommandFeedback();
    if (sendBleHidState(command, true)) {
      delay(20);
      sendBleHidState(command, false);
      return true;
    }
    return false;
  }
  return transmitLocalIrCommand(command);
}
