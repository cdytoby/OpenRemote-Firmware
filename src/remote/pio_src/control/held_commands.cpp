#include "control/held_commands.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "control/command_dispatch.h"
#include "input/touch_input.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/command_feedback.h"

static DeviceCommand *heldRepeatCommand = nullptr;
const DeviceCommand *heldBleHidCommand = nullptr;
static unsigned long nextIrRepeatMs = 0;
static uint16_t heldRepeatIntervalMs = IR_REPEAT_INTERVAL_MS;
static bool heldRepeatFromTouch = false;

// Starts or resumes Bluetooth if it is not running, and says why a key press
// cannot be sent. These presses used to disappear without a trace.
bool bluetoothReadyToSend() {
  if (!bleReady || bleSuspended) applyBluetoothState();
  if (bleReady && !bleSuspended && bleConnected) return true;
  Serial.printf("BLE HID: key not sent - %s\n",
                !bluetoothOn ? "Bluetooth is off" :
                !bleBonded ? "no TV is paired" :
                !bleReady || bleSuspended ? "Bluetooth is not running" : "the TV is not connected");
  return false;
}

static bool beginBleHidKeyHold(DeviceCommand *command) {
  if (!command || command->kind != DeviceCommand::BLE_HID ||
      isVoiceSearchCommand(command)) return false;
  if (heldBleHidCommand == command) return true;
  if (heldBleHidCommand) {
    sendBleHidState(*heldBleHidCommand, false);
    heldBleHidCommand = nullptr;
  }
  if (!bluetoothReadyToSend()) return false;
  if (!command->hidUsage) return false;
  bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
  if (!sendBleHidState(*command, true)) return false;
  heldBleHidCommand = command;
  flashCommandFeedback();
  Serial.printf("Bluetooth key hold: %s pressed\n", command->label);
  return true;
}

static void endBleHidKeyHold(const DeviceCommand *command = nullptr) {
  if (!heldBleHidCommand ||
      (command && command != heldBleHidCommand)) return;
  const DeviceCommand *released = heldBleHidCommand;
  heldBleHidCommand = nullptr;
  sendBleHidState(*released, false);
  bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
  Serial.printf("Bluetooth key hold: %s released\n", released->label);
}

void beginHeldIrCommand(DeviceCommand *command, bool repeat, bool fromTouch) {
  heldRepeatCommand = nullptr;
  heldRepeatFromTouch = false;
  if (!command) return;
  if (heldBleHidCommand && heldBleHidCommand != command) {
    endBleHidKeyHold();
  }
  if (isVoiceSearchCommand(command)) {
    beginVoiceSearchHold(command, fromTouch);
    lastWakeMs = millis();
    return;
  }
  bool chromecastCommand = command->kind == DeviceCommand::BLE_HID;
  bool irCommand = command->kind == DeviceCommand::PARSED ||
                   command->kind == DeviceCommand::RAW;
  if (chromecastCommand && !chromecastRepeatEnabled && !fromTouch) {
    beginBleHidKeyHold(command);
    lastWakeMs = millis();
    return;
  }
  RuntimeCommandResult result = transmitRuntimeCommand(command);
  if (result == RUNTIME_COMMAND_BUSY) {
    Serial.printf("%s ignored: another Wi-Fi command is being sent\n", command->label);
  }
  uint8_t deviceIndex = 0;
  uint8_t commandIndex = 0;
  bool trackedPower = locateRuntimeCommand(command, deviceIndex, commandIndex) &&
    runtimePowerRole(devices[deviceIndex], commandIndex) != RUNTIME_POWER_NONE;
  // Physical holds select their repeat policy by transport. Touch commands
  // retain their tile's explicit repeat request (currently only Voice Search
  // uses beginHeldIrCommand() from a touch tile).
  bool shouldRepeat = repeat;
  if (!fromTouch) {
    shouldRepeat = chromecastCommand ? chromecastRepeatEnabled
                 : irCommand ? irRepeatEnabled
                 : false;
  }
  if (result == RUNTIME_COMMAND_SENT && shouldRepeat && !trackedPower) {
    heldRepeatCommand = command;
    heldRepeatFromTouch = fromTouch;
    heldRepeatIntervalMs = fromTouch ? IR_REPEAT_INTERVAL_MS :
      (uint16_t)max(50, 1000 / (int)physicalRepeatRateHz);
    nextIrRepeatMs = millis() +
      (fromTouch ? IR_REPEAT_DELAY_MS : physicalRepeatDelayMs);
  }
  lastWakeMs = millis();
}

void endHeldIrCommand(DeviceCommand *command) {
  if (!command || heldBleHidCommand == command) {
    endBleHidKeyHold(command);
  }
  if (!command || heldVoiceSearchCommand == command) {
    endVoiceSearchHold(command);
  }
  if (!command || heldRepeatCommand == command) {
    heldRepeatCommand = nullptr;
    heldRepeatFromTouch = false;
  }
}

void serviceHeldIrRepeat(unsigned long now) {
  if (heldBleHidCommand) lastWakeMs = now;
  if (heldVoiceSearchCommand) {
    lastWakeMs = now;
    if (heldVoiceSearchFromTouch && !lvTouchDown) endVoiceSearchHold();
  }
  if (heldRepeatCommand && heldRepeatFromTouch && !lvTouchDown) {
    endHeldIrCommand();
    return;
  }
  if (!heldRepeatCommand || (int32_t)(now - nextIrRepeatMs) < 0) return;
  transmitRuntimeCommand(heldRepeatCommand);
  nextIrRepeatMs = now + heldRepeatIntervalMs;
}
