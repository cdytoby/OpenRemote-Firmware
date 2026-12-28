#include "bluetooth/bluetooth_hid.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>

#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "control/held_commands.h"
#include "model/device.h"
#include "ui/command_feedback.h"

static const uint8_t BLE_HID_INPUT_BYTES = 10;

const DeviceCommand *heldVoiceSearchCommand = nullptr;
uint8_t heldVoiceSearchPhysicalKey = 0;
bool heldVoiceSearchFromTouch = false;

BLEHIDDevice *bleHid = nullptr;
BLECharacteristic *bleKeyboardInput = nullptr;
BLECharacteristic *bleConsumerInput = nullptr;

static uint16_t legacyKeyboardUsageToConsumer(uint16_t usage) {
  switch (usage) {
    case 0x4A: return 0x0223;  // Home
    case 0x29: return 0x0224;  // Back / Escape
    case 0x52: return 0x0042;  // Up
    case 0x51: return 0x0043;  // Down
    case 0x50: return 0x0044;  // Left
    case 0x4F: return 0x0045;  // Right
    case 0x28: return 0x0041;  // Enter / OK
    default: return 0;
  }
}

bool isVoiceSearchCommand(const DeviceCommand *command) {
  return command && command->kind == DeviceCommand::BLE_HID &&
    (strcmp(command->id, "ble_voice_search") == 0 ||
     (command->hidReport == 2 && command->hidUsage == 0x0221));
}

// Set by OpenRemoteKeyCallbacks for the key report that is being sent.
volatile bool bleKeySent = false;

bool sendBleHidState(const DeviceCommand &command, bool pressed) {
  if (!bleConsumerInput ||
      (command.hidReport != 1 && command.hidReport != 2)) return false;
  uint8_t report[BLE_HID_INPUT_BYTES] = {0};
  if (pressed) {
    if (command.hidReport == 1) {
      uint16_t consumerUsage = legacyKeyboardUsageToConsumer(command.hidUsage);
      if (consumerUsage) {
        report[8] = (uint8_t)(consumerUsage & 0xFF);
        report[9] = (uint8_t)(consumerUsage >> 8);
      } else if (command.hidUsage <= 0xFF) {
        report[2] = (uint8_t)command.hidUsage;
      } else {
        return false;
      }
    } else {
      report[8] = (uint8_t)(command.hidUsage & 0xFF);
      report[9] = (uint8_t)(command.hidUsage >> 8);
    }
  }
  bleConsumerInput->setValue(report, sizeof(report));
  bleKeySent = false;
  bleConsumerInput->notify();   // calls onStatus() before it returns
  return bleKeySent;
}

bool beginVoiceSearchHold(const DeviceCommand *command, bool fromTouch) {
  if (!isVoiceSearchCommand(command)) return false;
  if (heldVoiceSearchCommand == command) return true;
  if (heldVoiceSearchCommand) endVoiceSearchHold();
  if (!bluetoothReadyToSend()) return false;
  if (!command->hidUsage) return false;

  if (atvvMicOpenPending || atvvMicClosePending) serviceAtvvVoice(millis());
  if (atvvAudioStarted) atvvStopAudio(ATVV_AUDIO_STOP_NEW_STREAM);
  resetAtvvVoiceSession();
  bleKeepAliveUntilMs = millis() + BLE_POST_CONNECT_GRACE_MS;
  flashCommandFeedback();
  heldVoiceSearchCommand = command;
  heldVoiceSearchFromTouch = fromTouch;
  heldVoiceSearchPhysicalKey = 0;

  if (atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK) {
    uint8_t streamId = atvvNextStreamId++;
    if (!atvvNextStreamId || atvvNextStreamId > 0x80) atvvNextStreamId = 1;
    if (!atvvStartAudio(ATVV_AUDIO_START_HTT, streamId)) {
      heldVoiceSearchCommand = nullptr;
      heldVoiceSearchFromTouch = false;
      resetAtvvVoiceSession();
      return false;
    }
    Serial.printf("Voice Search: hold-to-talk stream %u started\n", streamId);
    return true;
  }

  atvvVoiceState = ATVV_VOICE_SEARCH_REQUESTED;
  atvvSearchRequestedMs = millis();
  bool controlSent = atvvNotifyControl(ATVV_START_SEARCH);
  delay(12);
  if (!sendBleHidState(*command, true)) {
    heldVoiceSearchCommand = nullptr;
    heldVoiceSearchFromTouch = false;
    resetAtvvVoiceSession();
    return false;
  }
  delay(20);
  sendBleHidState(*command, false);
  Serial.printf("Voice Search: held start, HID click sent%s\n",
                controlSent ? "" : " (ATVV CTL not subscribed)");
  return true;
}

void endVoiceSearchHold(const DeviceCommand *command) {
  if (!heldVoiceSearchCommand ||
      (command && command != heldVoiceSearchCommand)) return;
  heldVoiceSearchCommand = nullptr;
  heldVoiceSearchFromTouch = false;
  heldVoiceSearchPhysicalKey = 0;
  if (atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK &&
      atvvAudioStarted) {
    atvvStopAudio(ATVV_AUDIO_STOP_BUTTON_RELEASE);
    Serial.println("Voice Search: hold-to-talk release sent AUDIO_STOP reason 02");
    resetAtvvVoiceSession();
    return;
  }
  if (atvvVoiceState != ATVV_VOICE_IDLE || atvvMicOpenPending) {
    atvvVoiceReleasePending = true;
    if (atvvAudioStarted) atvvStopAfterMs = millis();
    Serial.println(atvvAudioStarted
      ? "Voice Search: released, AUDIO_STOP queued"
      : "Voice Search: released before MIC_OPEN, stop deferred");
  }
}
