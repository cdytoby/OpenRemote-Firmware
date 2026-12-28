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

RuntimePowerRole runtimePowerRole(const Device &device, uint8_t commandIndex) {
  if (!device.powerTrackingEnabled) return RUNTIME_POWER_NONE;
  bool isOn = device.powerOnCommandIndex >= 0 &&
              commandIndex == (uint8_t)device.powerOnCommandIndex;
  bool isOff = device.powerOffCommandIndex >= 0 &&
               commandIndex == (uint8_t)device.powerOffCommandIndex;
  if (isOn && isOff) return RUNTIME_POWER_TOGGLE;
  if (isOn) return RUNTIME_POWER_ON;
  if (isOff) return RUNTIME_POWER_OFF;
  return RUNTIME_POWER_NONE;
}

int8_t activityPowerTarget(const Device &device, uint8_t commandIndex) {
  RuntimePowerRole role = runtimePowerRole(device, commandIndex);
  if (role == RUNTIME_POWER_NONE) return -1;
  return role == RUNTIME_POWER_OFF ? 0 : 1;
}

RuntimeCommandResult transmitRuntimeCommand(DeviceCommand *command,
                                            int8_t desiredPower) {
  uint8_t deviceIndex = 0;
  uint8_t commandIndex = 0;
  if (!locateRuntimeCommand(command, deviceIndex, commandIndex)) {
    return command && transmitIrCommand(*command)
      ? RUNTIME_COMMAND_SENT : RUNTIME_COMMAND_FAILED;
  }

  Device &device = devices[deviceIndex];
  RuntimePowerRole role = runtimePowerRole(device, commandIndex);
  if (desiredPower >= 0 && role != RUNTIME_POWER_NONE &&
      rememberedDeviceOn(device) == (desiredPower != 0)) {
    Serial.printf("Smart power skipped: %s already %s\n", device.name,
                  desiredPower ? "on" : "off");
    return RUNTIME_COMMAND_SKIPPED;
  }
  if (!transmitIrCommand(*command)) return RUNTIME_COMMAND_FAILED;

  if (desiredPower >= 0 && role != RUNTIME_POWER_NONE) {
    rememberDevicePower(device, desiredPower != 0);
  }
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
